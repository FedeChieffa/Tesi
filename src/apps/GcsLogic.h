/*
 * GcsLogic.h
 *
 *  Created on: 19 ago 2025
 *      Author: fedec
 */

#ifndef APPS_GCSLOGIC_H_
#define APPS_GCSLOGIC_H_

#pragma once
#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/lifecycle/LifecycleOperation.h"
#include <deque>
#include <vector>
#include <string>

class GcsLogic : public inet::ApplicationBase
{
  protected:
    int numPads = 2;

    struct DroneReq {
        int uavId;
        double soc;
        double x=0,y=0;
        omnetpp::simtime_t tReq;
    };
    struct Pad {
        omnetpp::simtime_t freeAt = 0;
        int uavId = -1;
    };

    std::deque<DroneReq> queue;
    std::vector<Pad> pads;

  protected:
    virtual void initialize(int stage) override;
    virtual int numInitStages() const override { return inet::NUM_INIT_STAGES; }
    virtual void handleMessageWhenUp(omnetpp::cMessage *msg) override;

    void onMqttDeliver(omnetpp::cMessage *msg);
    void trySchedule();

    omnetpp::simtime_t estimateFlightTime(double, double) const { return 10; }
    omnetpp::simtime_t estimateChargeTime(double soc) const { return (1.0 - soc) * 120; }
    void mqttPublish(const std::string& topic, const std::string& payload);

    virtual void handleStartOperation(inet::LifecycleOperation *operation) override {}
    virtual void handleStopOperation(inet::LifecycleOperation *operation) override {}
    virtual void handleCrashOperation(inet::LifecycleOperation *operation) override {}
};

#endif /* APPS_GCSLOGIC_H_ */
