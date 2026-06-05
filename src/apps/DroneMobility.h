#ifndef __TESI_DRONEMOBILITY_H_
#define __TESI_DRONEMOBILITY_H_

#include "inet/common/INETDefs.h"
#include "inet/mobility/base/MovingMobilityBase.h"

using namespace inet;

namespace tesi {

class DroneMobility : public MovingMobilityBase
{
  protected:
    enum State {
        WANDERING,
        TARGETING,
        HOVERING
    };

    State state = WANDERING;
    Coord targetPosition;
    Coord previousPosition;

    double speed;
    simtime_t waitTime;

    cMessage *waitTimer = nullptr;

  public:
    DroneMobility();
    virtual ~DroneMobility();

  protected:
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *msg) override;
    virtual void move() override;

    void pickRandomTarget();
    void setExplicitTarget(Coord target);
    void resumeWandering();
};

}

#endif
