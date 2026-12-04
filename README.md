# UAVHUD

A Qt 6 / C++17 application that displays a video stream together with flight
instruments driven by MAVLink telemetry. GStreamer receives and decodes video;
Qt Quick draws the instruments and configuration interface, and OpenGL combines
both layers.

## Build and run (Ubuntu/Linux)

Install the development dependencies and the QML and GStreamer runtime modules:

```sh
sudo apt install build-essential pkg-config qt6-base-dev qt6-declarative-dev \
  qt6-serialport-dev libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev \
  gstreamer1.0-plugins-base gstreamer1.0-plugins-good \
  gstreamer1.0-plugins-bad gstreamer1.0-libav \
  qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-controls \
  qml6-module-qtquick-templates qml6-module-qtquick-layouts \
  qml6-module-qtquick-dialogs qml6-module-qtquick-shapes \
  qml6-module-qtqml-workerscript
```

From the project root:

```sh
make -j"$(nproc)"
./uavhud
```

The Makefile compiles each source separately, runs Qt's `moc` for the headers
that declare `Q_OBJECT`, and places generated files in `build/`. Run `make clean`
to remove build outputs. Use `MOC=/path/to/moc` if Qt is installed in a
nonstandard location. MAVLink headers are bundled under `third_party/mavlink`.

Run the executable from the project root so it can find `qml/` and `huds/`.
Press **M** to open or close the configuration menu.

## Operation

- **Video:** select a local capture device or configure an RTSP URL. The menu
  displays encoding, resolution, negotiated frame rate and connection status.
  RTSP uses GStreamer's default transport negotiation and buffering.
- **Telemetry:** select UDP, TCP or serial reception. UDP listens on the selected
  local port (default 14550). Telemetry and video operate independently.
- **HUD:** the Default project is loaded at startup. Select or import a trusted
  HUD project, show/hide instruments, or change the stacking order of sibling
  instruments. Instrument preferences are stored in each project's `layout.json`.

The last successful video and telemetry configurations are saved separately and
restored in the interface at startup. A source is automatically opened only if
it was connected when the application last closed normally. An open UDP or serial
receiver waiting for telemetry also counts as connected. A failed attempt or
manual disconnection does not erase the saved settings. Older settings without
saved connection state default to disconnected. Normal connection and decoding
errors are printed to the terminal.

## Source layout

```text
src/
  main.cpp                         Application startup and rendering loop
  configuration/                   Menu-facing configuration and persistence
  telemetry/                       MAVLink receiver, data and QML adapter
  video/                           GStreamer video receiver and device enumeration
  rendering/                       Window, Qt Quick renderer, texture and composition
  hud/                             HUD loading, instrument registration and preferences
qml/                               Main scene and configuration interface
huds/                              HUD projects and per-project preferences
third_party/mavlink/                Bundled MAVLink protocol headers
tests/                            Optional regression test and telemetry test sender
docs/                             HUD project contract
```

See `docs/hud.md` for the HUD project format. Run `make test` for an optional
headless HUD-manager regression test. The separate `tests/test_telemetry.py`
script can provide sample MAVLink telemetry (requires `pymavlink`). Neither
helper is invoked by the normal application.
