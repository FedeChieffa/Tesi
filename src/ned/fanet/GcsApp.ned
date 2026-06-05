package tesi_drone_charging_alg.ned.fanet;

import inet.applications.contract.IApp;

simple GcsApp like IApp
{
    parameters:
        int localPort = default(5000);
        @display("i=block/app");
        int numPads = default(3);
        string padLocations = default("");
        bool debug = default(false);
    gates:
        input socketIn;
        output socketOut;
}