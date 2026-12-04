# HUD projects

A HUD project is a directory under `huds/` containing `HUD.qml` and optionally
`layout.json`. A project may contain additional QML files and assets. The HUD
menu selects existing projects or imports a trusted directory. Imports execute
QML in the application's engine, not a sandbox.

The Default project is selected at startup. Diagnostic provides numerical
flight readouts; LayoutTest demonstrates nested instruments, stacking and
animations. The HUD menu allows visibility and sibling stacking changes and
persists these preferences independently for each project.

## QML contract

`import UAVHUD 1.0` provides `Instrument`, a `QQuickItem` with a `name` and an
optional `description`. The HUD root must be an ordinary Item. Instruments must
have unique, nonempty, stable names and must be direct children of the root or
of another Instrument. Other graphics may be arbitrary descendants.

The `telemetry` context object exposes the following values:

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

Unavailable measurements are represented by NaN. The adapter commits a complete
snapshot before issuing notifications. A HUD should handle unavailable data.

## Preferences

`layout.json` stores overrides keyed by instrument name. The saved parent name
prevents stacking overrides from being applied after reparenting. `visible`, `z`
and `rank` preserve instrument visibility and sibling stacking. Existing
`offsetX` and `offsetY` values are still loaded for compatibility with earlier
projects; new position changes can be made in the HUD's QML source.

For a malformed preferences file, the application uses the QML defaults and
leaves the original file untouched. Correct or remove that file and select the
project again to restore preference changes. Invalid HUD source retains the
previous project.

## Regression test

```sh
make test
```

The test uses a temporary project directory and checks loading, validation,
import, hierarchy, visibility, layer order and persistence without modifying the
actual HUD projects. It does not exercise live video rendering or networking.
