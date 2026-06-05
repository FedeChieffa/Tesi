package tesi_drone_charging_alg.ned.fanet;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;
import inet.visualizer.canvas.integrated.IntegratedCanvasVisualizer;
import inet.node.inet.WirelessHost;
import tesi_drone_charging_alg.ned.fanet.UAVNode;

network FANET_Charging
{
    parameters:
        int numUav = default(6);
        int numClients = default(4);

        @display("bgi=background/quadrants_overlap,s;bgb=2000,2000");
    submodules:
        radioMedium: Ieee80211ScalarRadioMedium {
            @display("p=152,104");
        }
        visualizer: IntegratedCanvasVisualizer {
            @display("p=156,321");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=497,104");
            config = xml("<config><interface hosts='**' address='192.168.x.x' netmask='255.255.0.0'/></config>");
        }

        // --- GROUND CONTROL STATION ---
        gcs: GcsHost {
            @display("p=749,776;i=device/receiverdish");
        }

        // --- DRONI ---
        uavNode[numUav]: UAVNode {
            @display("p=1455,934;i=misc/drone");
        }

        // --- STAZIONI DI RICARICA ---
        ChargingPad_1: ChargingPad {
            @display("p=232,681;i=misc/solarpanel");
        }
        ChargingPad_2: ChargingPad {
            @display("p=661,1475;i=misc/solarpanel");
        }
        ChargingPad_3: ChargingPad {
            @display("p=1563,693;i=misc/solarpanel");
        }
        ChargingPad_4: ChargingPad {
            @display("p=1347,1475;i=misc/solarpanel");
        }
//        ChargingPad_5: ChargingPad {
//           @display("p=926,148;i=misc/solarpanel");
//       }

        // --- NODI CLIENT ---
        groundClient[numClients]: WirelessHost {
            @display("p=361,1106;i=misc/person3");
        }
        groundServer_UDP: WirelessHost {
            @display("p=1046,697;i=device/server");
        }
        groundServer_TCP: WirelessHost {
            @display("p=597,521;i=device/server");
        }
}
