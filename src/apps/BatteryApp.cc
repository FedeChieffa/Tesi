#include "BatteryApp.h"

#include <string>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cmath>
#include <map>

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"

using namespace inet;
using namespace omnetpp;

Define_Module(BatteryApp);

int BatteryApp::numInitStages() const { return NUM_INIT_STAGES; }

void BatteryApp::initialize(int stage)
{
    ApplicationBase::initialize(stage);

    if (stage == INITSTAGE_LOCAL) {
        batteryCapacityJ = par("batteryCapacityJ");
        currentEnergyJ = par("initialChargeJ").doubleValue();
        soc = currentEnergyJ / batteryCapacityJ;

        idlePowerW = par("idlePowerW");
        movePowerFactor = par("movePowerFactor");
        chargePowerW = par("chargePowerW");

        fixedSocRequest = par("socRequest");
        socTarget = par("socTarget");
        safetyMinSoc = par("safetyMinSoc");

        period = par("period");
        telemetryPeriod = 1.0;
        gcsPort = par("gcsPort");
        debug = par("debug");

        if (par("extraLoadW").getType() == cPar::DOUBLE) extraLoadW = par("extraLoadW");
        else extraLoadW = 0.0;

        state = IDLE;

        socSignal = registerSignal("socSignal");
        tickMsg = new cMessage("batteryTick");
        telemetryMsg = new cMessage("telemetryTick");

        cModule *host = getContainingNode(this);
        mobilityModuleRef = host->getSubmodule("mobility");
        if (mobilityModuleRef) {
            mobilityModule = dynamic_cast<IMobility *>(mobilityModuleRef);
        }

        areaMaxX = 2000.0; areaMaxY = 2000.0;
        if (mobilityModuleRef && mobilityModuleRef->hasPar("constraintAreaMaxX"))
            areaMaxX = mobilityModuleRef->par("constraintAreaMaxX").doubleValue();
        if (mobilityModuleRef && mobilityModuleRef->hasPar("constraintAreaMaxY"))
            areaMaxY = mobilityModuleRef->par("constraintAreaMaxY").doubleValue();

        calculateDynamicThreshold();
    }
    else if (stage == INITSTAGE_APPLICATION_LAYER) {
        socket.setOutputGate(gate("socketOut"));
        socket.bind(par("localPort").intValue());
        socket.setCallback(this);
        gcsAddr = L3AddressResolver().resolve(par("gcsAddress").stringValue());
    }
}

void BatteryApp::calculateDynamicThreshold()
{
    double maxDist = sqrt(areaMaxX * areaMaxX + areaMaxY * areaMaxY);
    double returnSpeed = 10.0;
    if (mobilityModuleRef && mobilityModuleRef->hasPar("speed"))
        returnSpeed = mobilityModuleRef->par("speed").doubleValue();
    double timeToReturn = maxDist / returnSpeed;
    double maxPowerConsumption = idlePowerW + (movePowerFactor * returnSpeed) + extraLoadW;
    double energyRequired = (maxPowerConsumption * timeToReturn) * 1.15;
    double minSafeSoc = energyRequired / batteryCapacityJ;
    double offset = getParentModule()->getIndex() * 0.01;
    socRequest = std::max(minSafeSoc, safetyMinSoc) + offset;
}

void BatteryApp::handleMessageWhenUp(cMessage *msg)
{
    if (msg == tickMsg) {
        if (state != DEAD) {
            onTick();
            if (state != DEAD) scheduleAt(simTime() + period, tickMsg);
        }
    }
    else if (msg == telemetryMsg) {
        if (state != DEAD) {
            sendTelemetry();
            scheduleAt(simTime() + telemetryPeriod, telemetryMsg);
        }
    }
    else {
        if (state == DEAD) { delete msg; return; }
        if (msg->getArrivalGateId() == gate("socketIn")->getId()) {
            socket.processMessage(msg);
        } else {
            delete msg;
        }
    }
}

void BatteryApp::handleStartOperation(LifecycleOperation *operation) {
    if (tickMsg && !tickMsg->isScheduled()) scheduleAt(simTime() + period, tickMsg);
    if (telemetryMsg && !telemetryMsg->isScheduled()) scheduleAt(simTime() + telemetryPeriod, telemetryMsg);
    resumeDrone();
}

void BatteryApp::handleStopOperation(LifecycleOperation *operation) {
    cancelEvent(tickMsg); cancelEvent(telemetryMsg); socket.close();
}

void BatteryApp::handleCrashOperation(LifecycleOperation *operation) {
    cancelEvent(tickMsg); cancelEvent(telemetryMsg); socket.destroy();
}

void BatteryApp::finish() {
    ApplicationBase::finish();
    cancelAndDelete(tickMsg); cancelAndDelete(telemetryMsg);
}

void BatteryApp::socketDataArrived(UdpSocket *socket, Packet *packet) { handleAuth(packet); }
void BatteryApp::socketErrorArrived(UdpSocket *socket, Indication *indication) { delete indication; }
void BatteryApp::socketClosed(UdpSocket *socket) {}

void BatteryApp::onTick()
{
    if (state == DEAD) return;

    static std::map<int, double> lastRetry;

    double dt = period.dbl();
    double powerUsed = 0;

    switch (state) {
        case IDLE:
        case REQ_SENT:
        case MOVING_TO_PAD:
        case MOVING_TO_QUEUE:
            if (mobilityModule)
                        powerUsed = idlePowerW
                        + (movePowerFactor * mobilityModule->getCurrentVelocity().length())
                        + extraLoadW;
            else powerUsed = idlePowerW + extraLoadW;
            currentEnergyJ -= powerUsed * dt;
            break;

        case WAITING_QUEUE:
            powerUsed = 10.0;
            currentEnergyJ -= powerUsed * dt;
            break;

        case CHARGING:
            currentEnergyJ += chargePowerW * dt;
            if (currentEnergyJ > batteryCapacityJ) currentEnergyJ = batteryCapacityJ;
            break;

        case DEAD:
            return;
    }

    if (currentEnergyJ <= 0 && state != CHARGING) {
        currentEnergyJ = 0; soc = 0;
        emit(socSignal, soc);
        state = DEAD;
        EV_WARN << "Drone " << getParentModule()->getIndex() << ": BATTERIA ESAURITA!" << endl;
        sendRelease();
        stopDrone();
        return;
    }

    soc = currentEnergyJ / batteryCapacityJ;
    emit(socSignal, soc);

    if (state == REQ_SENT || state == MOVING_TO_QUEUE || state == WAITING_QUEUE) {
        int myId = getParentModule()->getIndex();
        if (simTime().dbl() - lastRetry[myId] >= 5.0) {
            sendChargeRequest();
            lastRetry[myId] = simTime().dbl();
        }
    }

    if (state == IDLE && soc < socRequest) {
        sendChargeRequest();
        state = REQ_SENT;
        lastRetry[getParentModule()->getIndex()] = simTime().dbl();
    }
    else if (state == MOVING_TO_PAD) {
        if (mobilityModule->getCurrentPosition().distance(assignedPadPos) <= 20.0) {
            EV_INFO << "Drone " << getParentModule()->getIndex() << ": Arrivato al Pad " << assignedPadId << endl;
            state = CHARGING;
            stopDrone();
        }
    }
    else if (state == MOVING_TO_QUEUE) {
        if (mobilityModule->getCurrentPosition().distance(parkingPos) <= 20.0) {
            EV_INFO << "Drone " << getParentModule()->getIndex() << ": Arrivato al parcheggio." << endl;
            state = WAITING_QUEUE;
            stopDrone();
        }
    }
    else if (state == CHARGING) {
        if (soc >= socTarget) {
            EV_INFO << "Drone " << getParentModule()->getIndex() << ": Ricarica finita." << endl;
            sendRelease();
            state = IDLE;
            resumeDrone();
        }
    }
}

void BatteryApp::sendTelemetry()
{
    if (state == DEAD) return;
    char buf[128];
    Coord pos = mobilityModule ? mobilityModule->getCurrentPosition() : Coord::ZERO;
    int socInt = (int)(soc * 100);
    sprintf(buf, "TEL %d %d %d %d %d", getParentModule()->getIndex(), (int)pos.x, (int)pos.y, (int)pos.z, socInt);
    Packet *packet = new Packet("Telemetry");
    packet->insertAtBack(makeShared<BytesChunk>(std::vector<uint8_t>(buf, buf + strlen(buf))));
    socket.sendTo(packet, gcsAddr, gcsPort);
}

void BatteryApp::sendChargeRequest()
{
    char buf[128];
    Coord pos = mobilityModule->getCurrentPosition();
    int socInt = (int)(soc * 100);
    sprintf(buf, "REQ %d %d %d %d %d", getParentModule()->getIndex(), (int)pos.x, (int)pos.y, (int)pos.z, socInt);
    Packet *packet = new Packet("ChargeRequest");
    packet->insertAtBack(makeShared<BytesChunk>(std::vector<uint8_t>(buf, buf + strlen(buf))));
    socket.sendTo(packet, gcsAddr, gcsPort);
}

void BatteryApp::sendRelease()
{
    int padToSend = (assignedPadId != -1) ? assignedPadId : -1;
    char buf[64];
    sprintf(buf, "RELEASE %d %d", padToSend, getParentModule()->getIndex());
    Packet *packet = new Packet("ChargeRelease");
    packet->insertAtBack(makeShared<BytesChunk>(std::vector<uint8_t>(buf, buf + strlen(buf))));
    socket.sendTo(packet, gcsAddr, gcsPort);
    assignedPadId = -1;
}

void BatteryApp::handleAuth(Packet *pk)
{
    auto chunk = pk->peekDataAsBytes();
    std::string msgStr(reinterpret_cast<const char*>(chunk->getBytes().data()), chunk->getBytes().size());
    std::replace(msgStr.begin(), msgStr.end(), ':', ' ');
    std::replace(msgStr.begin(), msgStr.end(), ',', ' ');

    if (msgStr.find("RES ASSIGNED") == 0) {
        int padId = -1, xInt = 0, yInt = 0, zInt = 0, dynTargetInt = 80;
        int parsed = sscanf(msgStr.c_str(), "RES ASSIGNED %d %d %d %d %d", &padId, &xInt, &yInt, &zInt, &dynTargetInt);
        if (parsed >= 4) {
            assignedPadId = padId;
            assignedPadPos = Coord(xInt, yInt, zInt);
            state = MOVING_TO_PAD;

            if (parsed == 5) {
                this->socTarget = dynTargetInt / 100.0;
                if (this->socTarget < socRequest + 0.10) {
                    this->socTarget = std::max(0.80, socRequest + 0.15);
                    EV_INFO << "Target GCS troppo basso. Forzato a: " << (this->socTarget * 100) << "%" << endl;
                }
            }
            updateMobilityTarget(assignedPadPos);
        }
    }
    else if (msgStr.find("RES WAITING") == 0) {
        int padId = -1, xInt = 0, yInt = 0, zInt = 0, dummyInt = 0;
        if (sscanf(msgStr.c_str(), "RES WAITING %d %d %d %d %d", &padId, &xInt, &yInt, &zInt, &dummyInt) >= 4) {
            parkingPos = Coord(xInt, yInt, zInt);
            if (state != WAITING_QUEUE) {
                state = MOVING_TO_QUEUE;
                updateMobilityTarget(parkingPos);
            }
        }
    }
    delete pk;
}

void BatteryApp::stopDrone() {
    if (mobilityModuleRef) updateMobilityTarget(mobilityModule->getCurrentPosition());
}

void BatteryApp::resumeDrone() {
    if (!mobilityModuleRef) return;
    cMsgPar *pReset = new cMsgPar("resumeMission");
    pReset->setBoolValue(true);
    cMessage *resetMsg = new cMessage("resetMobility");
    resetMsg->addPar(pReset);
    sendDirect(resetMsg, mobilityModuleRef, "in");
}

void BatteryApp::updateMobilityTarget(Coord pos) {
    if (!mobilityModuleRef) return;
    cMessage *cmd = new cMessage("setTarget");
    cMsgPar *pX = new cMsgPar("targetX"); pX->setDoubleValue(pos.x); cmd->addPar(pX);
    cMsgPar *pY = new cMsgPar("targetY"); pY->setDoubleValue(pos.y); cmd->addPar(pY);
    cMsgPar *pZ = new cMsgPar("targetZ"); pZ->setDoubleValue(pos.z); cmd->addPar(pZ);
    sendDirect(cmd, mobilityModuleRef, "in");
}
