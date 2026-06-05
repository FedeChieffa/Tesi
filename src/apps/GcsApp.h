#ifndef __TESI_GCSAPP_H_
#define __TESI_GCSAPP_H_

#include <vector>
#include <queue>
#include <string>

#include "inet/common/INETDefs.h"
#include "inet/applications/base/ApplicationBase.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"
#include "inet/common/geometry/common/Coord.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/common/lifecycle/ModuleOperations.h"

using namespace inet;

struct ChargingPad {
    int id;
    Coord position;
    bool isBusy;
    int assignedDroneId;
    ChargingPad(int i, Coord pos) : id(i), position(pos), isBusy(false), assignedDroneId(-1) {}
};

struct QueuedDrone {
    int droneId;
    L3Address address;
    int port;
    Coord position;
    double soc;

    bool operator<(const QueuedDrone& other) const {
        return soc > other.soc;
    }
};

class GcsApp : public ApplicationBase, public UdpSocket::ICallback
{
  protected:
    UdpSocket socket;
    std::vector<ChargingPad> pads;

    std::priority_queue<QueuedDrone> waitingQueue;

    int localPort;
    bool debug;

  public:
    GcsApp() {}
    virtual ~GcsApp() {}

    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

  protected:
    virtual int numInitStages() const override;
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *msg) override;

    virtual void socketDataArrived(UdpSocket *socket, Packet *packet) override;
    virtual void socketErrorArrived(UdpSocket *socket, Indication *indication) override;
    virtual void socketClosed(UdpSocket *socket) override;

    void parsePadLocations(const char *configString);
    int findNearestAvailablePad(Coord dronePos);
    int findNearestPadAnyStatus(Coord dronePos);

    // --- MODIFICA 3: Helper per calcolo dinamico ---
    double calculateDynamicTarget();
    // -----------------------------------------------

    // --- MODIFICA 4: Aggiornata firma per includere targetSoc ---
    void sendResponse(const L3Address& destAddr, int destPort, const std::string& status, int padId, Coord padPos, double targetSoc = 0.80);
    // ------------------------------------------------------------

    void processNextInQueue();
};

#endif
