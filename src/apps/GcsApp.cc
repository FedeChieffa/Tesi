#include "GcsApp.h"

#include <limits>
#include <iostream>
#include <vector>
#include <algorithm>

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

using namespace inet;
using namespace omnetpp;

Define_Module(GcsApp);

int GcsApp::numInitStages() const { return NUM_INIT_STAGES; }

void GcsApp::initialize(int stage)
{
    ApplicationBase::initialize(stage);

    if (stage == INITSTAGE_LOCAL) {
        localPort = par("localPort");
        debug = par("debug");
        parsePadLocations(par("padLocations").stringValue());
    }
    else if (stage == INITSTAGE_APPLICATION_LAYER) {
        socket.setOutputGate(gate("socketOut"));
        socket.bind(localPort);
        socket.setCallback(this);
    }
}

void GcsApp::handleMessageWhenUp(cMessage *msg)
{
    if (msg->getArrivalGateId() == gate("socketIn")->getId()) {
        socket.processMessage(msg);
    } else {
        delete msg;
    }
}

void GcsApp::parsePadLocations(const char *configString)
{
    EV_INFO << "GCS: Parsing stazioni di ricarica: '" << configString << "'" << endl;
    cStringTokenizer tokenizer(configString, ";");
    int idCount = 0;
    pads.clear();

    while (tokenizer.hasMoreTokens()) {
        const char *token = tokenizer.nextToken();
        cStringTokenizer coordTokenizer(token, ", ");
        std::vector<double> coords;
        while (coordTokenizer.hasMoreTokens()) {
            const char *c = coordTokenizer.nextToken();
            if (c && strlen(c) > 0) coords.push_back(atof(c));
        }
        if (coords.size() >= 3) {
            pads.push_back(ChargingPad(idCount, Coord(coords[0], coords[1], coords[2])));
            idCount++;
        }
    }
    for(auto& p : pads) {
        p.isBusy = false;
        p.assignedDroneId = -1;
    }
}

int GcsApp::findNearestAvailablePad(Coord dronePos)
{
    if (pads.empty()) return -1;
    int bestIdx = -1;
    double minDistance = std::numeric_limits<double>::max();

    for (int i = 0; i < (int)pads.size(); ++i) {
        if (!pads[i].isBusy) {
            double dist = dronePos.distance(pads[i].position);
            if (dist < minDistance) {
                minDistance = dist;
                bestIdx = i;
            }
        }
    }
    return bestIdx;
}

int GcsApp::findNearestPadAnyStatus(Coord dronePos)
{
    if (pads.empty()) return -1;
    int bestIdx = 0;
    double minDistance = std::numeric_limits<double>::max();

    for (int i = 0; i < (int)pads.size(); ++i) {
        double dist = dronePos.distance(pads[i].position);
        if (dist < minDistance) {
            minDistance = dist;
            bestIdx = i;
        }
    }
    return bestIdx;
}

double GcsApp::calculateDynamicTarget()
{
    int queueSize = waitingQueue.size();
    if (queueSize >= 2) return 0.60;
    if (queueSize == 1) return 0.75;
    return 0.95;
}

void GcsApp::sendResponse(const L3Address& destAddr, int destPort, const std::string& status, int padId, Coord padPos, double targetSoc)
{
    char buf[256];
    sprintf(buf, "RES %s %d %d %d %d %.2f", status.c_str(), padId, (int)padPos.x, (int)padPos.y, (int)padPos.z, targetSoc);

    std::vector<uint8_t> data(buf, buf + strlen(buf));
    Packet *packet = new Packet("ChargingResponse");
    packet->insertAtBack(makeShared<BytesChunk>(data));
    socket.sendTo(packet, destAddr, destPort);
}

void GcsApp::processNextInQueue()
{
    if (waitingQueue.empty()) return;

    for (auto &pad : pads) {
        if (!pad.isBusy && !waitingQueue.empty()) {
            QueuedDrone next = waitingQueue.top();
            waitingQueue.pop();

            pad.isBusy = true;
            pad.assignedDroneId = next.droneId;

            double dynTarget = calculateDynamicTarget();

            EV_INFO << "GCS: Coda processata. Pad " << pad.id << " assegnato a Drone " << next.droneId
                    << " con Target SOC: " << (dynTarget * 100) << "%" << endl;
            sendResponse(next.address, next.port, "ASSIGNED", pad.id, pad.position, dynTarget);
        }
    }
}

void GcsApp::socketDataArrived(UdpSocket *socket, Packet *packet)
{
    auto chunk = packet->peekDataAsBytes();
    std::string msgStr(reinterpret_cast<const char*>(chunk->getBytes().data()), chunk->getBytes().size());

    auto srcAddr = packet->getTag<L3AddressInd>()->getSrcAddress();
    auto srcPort = packet->getTag<L4PortInd>()->getSrcPort();

    std::string safeMsg = msgStr;
    std::replace(safeMsg.begin(), safeMsg.end(), ':', ' ');
    std::replace(safeMsg.begin(), safeMsg.end(), ',', ' ');

    if (safeMsg.find("REQ") == 0) {
        int droneId = 0;
        double x = 0, y = 0, z = 0, droneSoc = 1.0;

        int parsed = sscanf(safeMsg.c_str(), "REQ %d %lf %lf %lf %lf", &droneId, &x, &y, &z, &droneSoc);
        if (parsed < 4) { delete packet; return; }

        Coord dronePos(x, y, z);

        bool alreadyTracked = false;
        for (const auto& pad : pads) if (pad.assignedDroneId == droneId) alreadyTracked = true;

        if (!alreadyTracked) {
            int padIdx = findNearestAvailablePad(dronePos);

            if (padIdx != -1) {
                pads[padIdx].isBusy = true;
                pads[padIdx].assignedDroneId = droneId;
                double dynTarget = calculateDynamicTarget();

                EV_INFO << "GCS: Drone " << droneId << " autorizzato su Pad " << pads[padIdx].id << " (SOC: " << droneSoc << ")" << endl;
                sendResponse(srcAddr, srcPort, "ASSIGNED", pads[padIdx].id, pads[padIdx].position, dynTarget);
            } else {
                bool alreadyInQueue = false;
                std::priority_queue<QueuedDrone> tempQueue = waitingQueue;
                while(!tempQueue.empty()) {
                    if (tempQueue.top().droneId == droneId) alreadyInQueue = true;
                    tempQueue.pop();
                }

                if (!alreadyInQueue) {
                    waitingQueue.push({droneId, srcAddr, srcPort, dronePos, droneSoc});
                    EV_INFO << "GCS: Stazioni piene. Drone " << droneId << " messo in coda." << endl;
                }

                int parkingPadIdx = findNearestPadAnyStatus(dronePos);
                sendResponse(srcAddr, srcPort, "WAITING", -1, pads[parkingPadIdx].position, 0.0);
            }
        }
    }
    else if (safeMsg.find("RELEASE") == 0) {
        int padId = -1, droneId = -1;
        if (sscanf(safeMsg.c_str(), "RELEASE %d %d", &padId, &droneId) >= 2) {
            bool actuallyFreed = false;
            for (auto &pad : pads) {
                if (pad.assignedDroneId == droneId) {
                    pad.isBusy = false;
                    pad.assignedDroneId = -1;
                    EV_INFO << "GCS: Pad " << pad.id << " liberato con successo da Drone " << droneId << endl;
                    actuallyFreed = true;
                    break;
                }
            }

            std::priority_queue<QueuedDrone> tempQueue;
            while (!waitingQueue.empty()) {
                if (waitingQueue.top().droneId == droneId) {
                    EV_INFO << "GCS: Drone " << droneId << " rimosso dalla coda di attesa (Morto in coda)." << endl;
                } else {
                    tempQueue.push(waitingQueue.top());
                }
                waitingQueue.pop();
            }
            waitingQueue = tempQueue;

            if (actuallyFreed) {
                processNextInQueue();
            }
        }
    }
    delete packet;
}

void GcsApp::handleStartOperation(LifecycleOperation *operation) {}
void GcsApp::handleStopOperation(LifecycleOperation *operation) { socket.close(); }
void GcsApp::handleCrashOperation(LifecycleOperation *operation) { socket.destroy(); }
void GcsApp::socketErrorArrived(UdpSocket *socket, Indication *indication) { delete indication; }
void GcsApp::socketClosed(UdpSocket *socket) {}
