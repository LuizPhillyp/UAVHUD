import QtQuick
import UAVHUD 1.0

Item{

    id: root
    function readout(value, digits, unit){

        return isNaN(value) ? "--" : value.toFixed(digits) + " " + unit

    }

    component Readout: Instrument{

        property string value: ""
        width: label.implicitWidth
        height: label.implicitHeight
        Text{

            id: label
            text: parent.value
            color: "lime"

        }

    }

    Instrument{

        name: "Attitude"
        description: "Pitch and roll readouts."
        x: 20; y: 20
        Readout{

            name: "Pitch"
            description: "Aircraft pitch in radians."
            value: "Pitch: " + root.readout(telemetry.pitch_rad,3,"rad")

        }

        Readout{

            name: "Roll"
            description: "Aircraft roll in radians."
            y: 27
            value: "Roll: " + root.readout(telemetry.roll_rad,3,"rad")

        }

    }

    Readout{

        name: "Airspeed"
        description: "Indicated airspeed."
        x:20
        y:74
        value: "Airspeed: " + root.readout(telemetry.airspeed_m_s,2,"m/s")

    }

    Readout{

        name: "Heading"
        description: "Aircraft heading."
        x:20
        y:101
        value: "Heading: " + root.readout(telemetry.heading_deg,0,"deg")

    }

    Readout{

        name: "Altitude"
        description: "Altitude above mean sea level."
        x:20
        y:128
        value: "MSL altitude: " + root.readout(telemetry.altitude_msl_m,2,"m")

    }

    Readout{

        name: "Vertical Speed"
        description: "Rate of climb or descent."
        x:20
        y:155
        value: "Vertical speed: " + root.readout(telemetry.vertical_speed_m_s,2,"m/s")

    }

    Readout{

        name: "AGL"
        description: "Height above terrain."
        x:20
        y:182
        value: "AGL altitude: " + root.readout(telemetry.altitude_agl_m,2,"m")

    }

    Readout{

        name: "Link"
        description: "Telemetry reception status."
        x:20
        y:209
        value: "Link: " + (telemetry.link_connected ? "Receiving" : "No data")

    }

}
