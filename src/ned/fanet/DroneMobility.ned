package tesi_drone_charging_alg.ned.fanet;

import inet.mobility.contract.IMobility;
import inet.mobility.base.MovingMobilityBase;

simple DroneMobility extends MovingMobilityBase like IMobility
{
    parameters:
        @display("i=block/cogwheel");
        @class(tesi::DroneMobility); 
        double speed @unit(mps) = default(8mps);
        double arriveRadius @unit(m) = default(5m);
        double waitTime @unit(s) = default(1s);
        
        double initialX @unit(m)= default(150m);
        double initialY @unit(m)= default(150m);
        double initialZ @unit(m)= default(0m);
        
    gates:
        input  ctrlIn;
        output ctrlOut;
        input in @directIn;
}
