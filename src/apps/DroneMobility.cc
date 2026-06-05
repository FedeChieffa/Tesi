#include "DroneMobility.h"

namespace tesi {

Define_Module(DroneMobility);

DroneMobility::DroneMobility()
{
}

DroneMobility::~DroneMobility()
{
    cancelAndDelete(waitTimer);
}

void DroneMobility::initialize(int stage)
{
    MovingMobilityBase::initialize(stage);

    if (stage == INITSTAGE_LOCAL) {
        speed = par("speed");
        waitTime = par("waitTime");
        waitTimer = new cMessage("waitTimer");

        pickRandomTarget();
    }
}

void DroneMobility::handleMessage(cMessage *msg)
{
    if (!msg->isSelfMessage()) {
        if (strcmp(msg->getName(), "setTarget") == 0) {
            double x = 0, y = 0, z = 0;
            if (msg->hasPar("targetX")) x = msg->par("targetX").doubleValue();
            if (msg->hasPar("targetY")) y = msg->par("targetY").doubleValue();
            if (msg->hasPar("targetZ")) z = msg->par("targetZ").doubleValue();

            EV_INFO << "DroneMobility: Ricevuto target ricarica: " << Coord(x,y,z) << endl;
            setExplicitTarget(Coord(x, y, z));
            delete msg;
            return;
        }
        else if (strcmp(msg->getName(), "resetMobility") == 0) {
            EV_INFO << "DroneMobility: Ricarica finita. Riprendo missione casuale." << endl;
            resumeWandering();
            delete msg;
            return;
        }
    }

    if (msg == waitTimer) {
        if (state != TARGETING) {
            pickRandomTarget();
        }
        return;
    }

    MovingMobilityBase::handleMessage(msg);
}

void DroneMobility::move()
{
    if (state == HOVERING) {
        lastVelocity = Coord::ZERO;
        return;
    }

    double distanceToTravel = speed * updateInterval.dbl();
    double distanceToTarget = lastPosition.distance(targetPosition);

    if (distanceToTarget <= distanceToTravel) {
        lastPosition = targetPosition;
        lastVelocity = Coord::ZERO;

        if (state == WANDERING) {
            state = HOVERING;
            scheduleAt(simTime() + waitTime, waitTimer);
            EV_INFO << "DroneMobility: Arrivato a waypoint. Attesa di " << waitTime << "s." << endl;
        }
        else if (state == TARGETING) {
            EV_INFO << "DroneMobility: Arrivato al Pad. Stop motori." << endl;
            state = HOVERING;
        }
    }
    else {
        Coord direction = targetPosition - lastPosition;
        double len = direction.length();
        if (len > 0) {
            Coord moveStep = direction * (distanceToTravel / len);
            lastPosition += moveStep;
            lastVelocity = moveStep / updateInterval.dbl();
        }
    }
}

void DroneMobility::resumeWandering()
{
    pickRandomTarget();
}

/*
void DroneMobility::pickRandomTarget()
{
    double x = uniform(constraintAreaMin.x, constraintAreaMax.x);
    double y = uniform(constraintAreaMin.y, constraintAreaMax.y);
    double z = uniform(constraintAreaMin.z, constraintAreaMax.z);

    targetPosition = Coord(x, y, z);
    state = WANDERING;

    if (waitTimer->isScheduled())
        cancelEvent(waitTimer);
}

*/
void DroneMobility::pickRandomTarget()
{
    int myId = getParentModule()->getIndex();

    int quadrant = myId % 4;

    double midX = (constraintAreaMin.x + constraintAreaMax.x) / 2.0;
    double midY = (constraintAreaMin.y + constraintAreaMax.y) / 2.0;

    double minX_quad, maxX_quad, minY_quad, maxY_quad;

    if (quadrant == 0) {
        // Quadrante 0: Alto-Sinistra
        minX_quad = constraintAreaMin.x;
        maxX_quad = midX;
        minY_quad = constraintAreaMin.y;
        maxY_quad = midY;
    }
    else if (quadrant == 1) {
        // Quadrante 1: Alto-Destra
        minX_quad = midX;
        maxX_quad = constraintAreaMax.x;
        minY_quad = constraintAreaMin.y;
        maxY_quad = midY;
    }
    else if (quadrant == 2) {
        // Quadrante 2: Basso-Sinistra
        minX_quad = constraintAreaMin.x;
        maxX_quad = midX;
        minY_quad = midY;
        maxY_quad = constraintAreaMax.y;
    }
    else {
        // Quadrante 3: Basso-Destra
        minX_quad = midX;
        maxX_quad = constraintAreaMax.x;
        minY_quad = midY;
        maxY_quad = constraintAreaMax.y;
    }

    double x = uniform(minX_quad, maxX_quad);
    double y = uniform(minY_quad, maxY_quad);
    double z = uniform(constraintAreaMin.z, constraintAreaMax.z);

    targetPosition = Coord(x, y, z);
    state = WANDERING;

    EV_INFO << "DroneMobility: Drone " << myId << " assegnato al Quadrante " << quadrant
            << ". Nuovo target limitato a: " << targetPosition << endl;

    if (waitTimer->isScheduled()) {
        cancelEvent(waitTimer);
    }
}

void DroneMobility::setExplicitTarget(Coord target)
{
    if (waitTimer->isScheduled()) {
        cancelEvent(waitTimer);
    }
    targetPosition = target;
    state = TARGETING;
}


} // namespace tesi
