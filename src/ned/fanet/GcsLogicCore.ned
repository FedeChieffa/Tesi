package tesi_drone_charging_alg.ned.fanet;

import inet.applications.contract.IApp;

simple GcsLogicCore like IApp
{
    parameters:
        @display("i=block/app");
        int localPort = default(5000);
        string policy = default("FCFS");
        
        int numPads = default(1);
        string padLocations = default(""); 
        double flightSpeed @unit(mps) = default(10mps);
        
        double padX      @unit(m) = default(100m);
        double padY      @unit(m) = default(100m);
        double padRadius @unit(m) = default(5m);
    gates:
        input  socketIn;  output socketOut;
        input  appIn;     output appOut;
}
