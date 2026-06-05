#ifndef __TESI_BATTERYAPP_H_
#define __TESI_BATTERYAPP_H_

#include "inet/common/INETDefs.h"
#include "inet/applications/base/ApplicationBase.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"
#include "inet/common/geometry/common/Coord.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/common/lifecycle/ModuleOperations.h"

using namespace inet;

class BatteryApp : public ApplicationBase, public UdpSocket::ICallback
{
  protected:
    enum State { IDLE, REQ_SENT, MOVING_TO_PAD, MOVING_TO_QUEUE, WAITING_QUEUE, CHARGING, DEAD};
    State state = IDLE;

    Coord assignedPadPos;
    Coord parkingPos;
    int assignedPadId = -1;

    double chargePowerW;
    double idlePowerW;
    double movePowerFactor;
    double extraLoadW;

    simtime_t period;
    simtime_t telemetryPeriod;
    simsignal_t socSignal;

    double socRequest;
    double fixedSocRequest;
    double socTarget;
    double safetyMinSoc;

    int gcsPort;
    double batteryCapacityJ;
    double currentEnergyJ;
    double soc = 1.0;

    L3Address gcsAddr;
    UdpSocket socket;
    cMessage *tickMsg = nullptr;
    cMessage *telemetryMsg = nullptr;

    IMobility* mobilityModule = nullptr;
    cModule* mobilityModuleRef = nullptr;

    double areaMaxX, areaMaxY;
    bool debug;

  public:
    BatteryApp() {}
    virtual ~BatteryApp() {}

    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

  protected:
    virtual int numInitStages() const override;
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *msg) override;
    virtual void finish() override;

    virtual void socketDataArrived(UdpSocket *socket, Packet *packet) override;
    virtual void socketErrorArrived(UdpSocket *socket, Indication *indication) override;
    virtual void socketClosed(UdpSocket *socket) override;

    virtual void onTick();
    virtual void sendChargeRequest();
    virtual void sendRelease();
    virtual void sendTelemetry();

    virtual void handleAuth(Packet *pk);
    virtual void stopDrone();
    virtual void resumeDrone();
    virtual void updateMobilityTarget(Coord pos);

    void calculateDynamicThreshold();
};

#endif
