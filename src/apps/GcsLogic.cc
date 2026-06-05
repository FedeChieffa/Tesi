#include "GcsLogic.h"
#include <sstream>
#include <string>

using namespace omnetpp;
using namespace inet;

Define_Module(GcsLogic);

void GcsLogic::initialize(int stage) {
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        numPads = par("numPads");
        pads.resize(numPads);
    }
}

void GcsLogic::handleMessageWhenUp(cMessage *msg) {
    if (msg->arrivedOn("appIn")) { onMqttDeliver(msg); delete msg; return; }
    delete msg;
}

void GcsLogic::onMqttDeliver(omnetpp::cMessage *msg) {
    std::string topic   = msg->par("topic").stringValue();
    std::string payload = msg->par("payload").stringValue();

    int uavId = -1;
    double soc = 0.0;

    try {
        size_t idpos  = payload.find("\"uavId\":");
        size_t socpos = payload.find("\"soc\":");
        if (idpos != std::string::npos) {
            size_t start = idpos + 8;
            size_t end   = payload.find_first_of(",}", start);
            uavId = std::stoi(payload.substr(start, end - start));
        }
        if (socpos != std::string::npos) {
            size_t start = socpos + 6;
            size_t end   = payload.find_first_of(",}", start);
            soc = std::stod(payload.substr(start, end - start));
        }
    } catch (...) {
        EV_WARN << "GCS: parse payload fallita: " << payload << "\n";
    }

    if (uavId >= 0) {
        DroneReq r; r.uavId = uavId; r.soc = soc; r.tReq = simTime();
        queue.push_back(r);
        trySchedule();
    }
}
void GcsLogic::trySchedule() {
    while (!queue.empty()) {
        int padIdx=0; simtime_t best=pads[0].freeAt;
        for (int i=1;i<numPads;i++) if (pads[i].freeAt < best) { best=pads[i].freeAt; padIdx=i; }

        auto r = queue.front(); queue.pop_front();

        simtime_t tArrival = simTime() + estimateFlightTime(r.x,r.y);
        simtime_t tStart   = std::max(tArrival, pads[padIdx].freeAt);
        simtime_t tCharge  = estimateChargeTime(r.soc);
        simtime_t tFinish  = tStart + tCharge;

        pads[padIdx].freeAt = tFinish;
        pads[padIdx].uavId  = r.uavId;

        std::ostringstream js;
        js << "{\"uavId\":"<<r.uavId<<",\"stationId\":0,\"padIndex\":"<<padIdx
           <<",\"etaStart\":"<<tStart.dbl()<<",\"etaFinish\":"<<tFinish.dbl()<<"}";
        std::string topic = "fanet/charge/offer/uav/" + std::to_string(r.uavId);
        mqttPublish(topic, js.str());
    }
}

void GcsLogic::mqttPublish(const std::string& topic, const std::string& payload) {
    auto *m = new cMessage("publish");
    m->addPar("topic").setStringValue(topic.c_str());
    m->addPar("payload").setStringValue(payload.c_str());
    send(m, "appOut");
}
