package tesi_drone_charging_alg.ned.fanet;

module ChargingPad
{
    parameters:
        @display("i=misc/solarpanel;is=vs");
        double radius @unit(m) = default(20m);
}

