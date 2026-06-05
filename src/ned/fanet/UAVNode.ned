package tesi_drone_charging_alg.ned.fanet;

import inet.node.inet.WirelessHost;
import inet.node.aodv.AodvRouter;

module UAVNode extends AodvRouter
{
    parameters:
        @display("i=device/cellphone");
}
