package tesi_drone_charging_alg.ned.fanet;

import inet.node.aodv.AodvRouter;

module GcsHost extends AodvRouter
{
    parameters:
        @display("p=933,75");
        hasUdp = true;
        numApps = default(1);
        app[0].typename = default("GcsLogicCore");
}
