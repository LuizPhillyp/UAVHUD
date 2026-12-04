# UAVHUD

UAVHUD is a desktop application for displaying live video from an aircraft together with flight instruments driven by telemetry. The video and instruments are combined into a head-up display (HUD), allowing a team on the ground to follow the aircraft's flight from the perspective of its onboard camera.

I developed this application as part of my undergraduate thesis in Computer Engineering at the Federal University of Espírito Santo (UFES), Brazil. The project was motivated by the needs of Aero Vitória Espírito Santo (AVES), a university team that designs, builds and tests aircraft for the SAE BRASIL AeroDesign competition. My goal was to provide a flexible tool for monitoring flight tests and a foundation that future members of the team could extend with their own instruments.

The application receives video and telemetry from available sources. It does not implement the airborne radio link or remotely control the aircraft.

## Connections

Press **M** to open or close the configuration menu. Video and telemetry can be configured and used independently.

### Video

The **Video** tab supports two sources:

- **Local capture device:** Select a camera or video capture device from the source list. Choose the encoding, resolution and frame rate from the options supported by the device.
- **Network:** Select Network and enter the IPv4 address of the RTSP server, its port and stream path. Alternatively, enter the complete RTSP URL directly (for example, `rtsp://192.168.1.10:8554/video`). Click **Connect** to start receiving the stream. The standard RTSP port is 554 when no port is specified. The application displays the detected encoding, resolution and frame rate when available.

### Telemetry

The **Telemetry** tab supports MAVLink through three types of connection:

| Connection | Configuration |
| --- | --- |
| UDP | Enter the local listening port (default: 14550) and click **Start**. Configure the transmitter to send MAVLink messages to the receiver computer's IP address and that port. |
| TCP | Enter the remote server's IPv4 address and port (default port: 5760), then click **Connect**. |
| Serial | Enter the serial device name (for example, `/dev/ttyUSB0`) and select the baud rate used by the transmitter, then click **Connect**. The connection uses 8 data bits, no parity, one stop bit and no flow control. |

The receiver handles `ATTITUDE`, `VFR_HUD` and `ALTITUDE` messages. Video and telemetry connection settings are saved separately. Sources that were connected when the application was last closed normally are opened again at startup.

## Default HUD

The default HUD is loaded when the application starts. It contains:

- **Artificial horizon:** shows pitch and roll through the horizon line and pitch ladder. Heading marks are also displayed along the horizon.
- **Aircraft symbol:** provides a fixed reference at the center of the HUD.
- **Airspeed:** moving scale and numerical airspeed in m/s.
- **Altitude:** moving scale and altitude above mean sea level in metres.
- **Heading:** numerical heading in degrees.
- **Vertical speed:** indicates the rate of climb or descent in m/s.
- **Link status:** displays `NO LINK` when supported telemetry messages are no longer being received.

The **HUD** tab allows users to select a project, show or hide instruments and change the stacking order of instruments within the same group. These preferences are saved for each project.

## Creating a HUD project

Each HUD project is a directory under `huds/` containing a main file named `HUD.qml`. Additional QML files, images and other resources can be placed in the same directory. Projects can also be imported through the **HUD** tab.

A project must follow a few rules:

- The root element of `HUD.qml` must be an ordinary QML `Item`, not an `Instrument`.
- Import `UAVHUD 1.0` to use the `Instrument` type, which extends the regular QML `Item` with a required non-empty `name` and an optional `description`.
- Each instrument must have a unique, stable name within the project.
- Instruments must be direct children of the root item or of another `Instrument`. Other graphical elements can be freely arranged inside them.
- Instrument visibility and stacking preferences are stored in an optional `layout.json` file. There is no need to create this file manually.

For example, a simple airspeed instrument can be defined as follows:

```qml
import QtQuick
import UAVHUD 1.0

Item {
    Instrument {
        name: "Airspeed"
        description: "Numerical airspeed indicator"
        width: 180
        height: 40

        Text {
            anchors.centerIn: parent
            color: "white"
            text: Number.isFinite(telemetry.airspeed_m_s)
                  ? telemetry.airspeed_m_s.toFixed(1) + " m/s"
                  : "---"
        }
    }
}
```

The `telemetry` context object exposes the following properties to QML:

| Property | Meaning |
| --- | --- |
| `pitch_rad` | Pitch in radians |
| `roll_rad` | Roll in radians |
| `airspeed_m_s` | Airspeed in m/s |
| `heading_deg` | Heading in degrees |
| `altitude_msl_m` | Altitude above mean sea level in metres |
| `vertical_speed_m_s` | Vertical speed in m/s |
| `altitude_agl_m` | Height above terrain in metres |
| `link_connected` | Whether supported telemetry messages are being received |

Unavailable numerical values are represented by `NaN`. Custom instruments should handle these values and use `link_connected` to identify stale telemetry. QML bindings automatically update instruments as the exposed properties change.

The [Default HUD](huds/Default/HUD.qml) can be used as a reference for more complex instruments. Only import trusted HUD projects, since their QML code runs inside the application without a sandbox.

## Dependencies

- C++17, GNU Make and pkg-config.
- Qt 6: Core, GUI, OpenGL, QML, Quick, Network and SerialPort.
- Qt Quick runtime modules: Controls, Layouts, Dialogs, Shapes and their runtime dependencies.
- GStreamer 1.0, including the app and video libraries, capture and RTSP/RTP plugins, and decoders appropriate for the video source.
- OpenGL and a compatible graphics driver.
- MAVLink C headers (included in `third_party/mavlink`).

The optional Python telemetry test sender requires `pymavlink`. It is not required for normal use of the application.

The application was developed and tested on Linux. Build and installation instructions will be documented separately.
