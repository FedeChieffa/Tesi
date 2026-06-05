package tesi_drone_charging_alg.ned.fanet;

import inet.applications.contract.IApp;

simple BatteryApp like IApp
{
    parameters:                
        @class(BatteryApp);
        @display("i=block/app"); 
        bool debug = default(false);
        double batteryCapacityJ @unit(J) = default(213444J);
        double initialChargeJ @unit(J)   = default(213444J);
        double idlePowerW @unit(W)       = default(115W);
        double movePowerFactor           = default(10.0);
        double extraLoadW @unit(W)       = default(0W); 
        double chargePowerW @unit(W)     = default(60W);
        double period @unit(s)      = default(1s);
        double socRequest           = default(0.30); 
        double socTarget            = default(0.80);
        double safetyMinSoc         = default(0.35); 
        
        double padRadius @unit(m)   = default(5m);
        
        string gcsAddress           = default("gcs");
        int    gcsPort              = default(5000);
        int    localPort;

        @signal[socSignal](type="double");
		@statistic[socSignal](title="State of Charge"; record=vector,mean,min);
        
    gates:
        input  socketIn @labels(UdpControlInfo/up);
        output socketOut @labels(UdpControlInfo/down);
}
