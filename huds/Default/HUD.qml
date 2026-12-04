import QtQuick
import QtQuick.Shapes
import UAVHUD 1.0

Item{

    id: hud
    clip: true

    FontMetrics{

        id: defaultFont

    }

    property string hudColor: "#ffffff"
    property real hudOpacity: 0.70

    property string outlineColor: "#000000"
    property real outlineOpacity: 0.70
    property real outlineWidth: 0.9
    property real hudLineWidth: 2.8

    property real horizonSlopeScale: 1.0

    property bool headingOnHorizon: true
    property real horizonHeadingTickWidth: 1.6
    property real horizonHeadingTickHeight: 6
    property real horizonHeadingMinorTickHeight: 3
    property real horizonHeadingPointerSize: 5
    property real horizonHeadingSpacing: 0.0055

    property real pitchPixelsPerRadianFactor: 0.9
    property int pitchLabelStepDeg: 15
    property real pitchLadderLineWidth: 2.4
    property real pitchLadderInnerGap: 90
    property real pitchLadderHookHeight: 5
    property real pitchPoleRadius: 11

    readonly property color foregroundColor: hudColor
    readonly property color edgeColor: outlineColor
    function alphaColor(base, opacity){

        return Qt.rgba(base.r, base.g, base.b,
                       base.a * Math.max(0, Math.min(1, opacity)))

    }

    function formatNumber(value, digits){

        return Number.isFinite(value) ? value.toFixed(digits) : "---"

    }

    function normalizeHeading(angle){

        return ((angle % 360) + 360) % 360

    }
    readonly property real rawRoll: telemetry.roll_rad
    readonly property real displayRoll: Math.atan2(horizonSlopeScale * Math.sin(rawRoll),
                                                    Math.cos(rawRoll))
    readonly property real pixelsPerRadian: height * pitchPixelsPerRadianFactor

    component HudLine: Item{

        id: line
        property real dx: 0
        property real dy: 0
        property real thickness: hud.hudLineWidth
        property color foreground: hud.foregroundColor
        property real foregroundOpacity: hud.hudOpacity
        property real edgeWidth: hud.outlineWidth
        readonly property real length: Math.hypot(dx, dy)
        width: length
        height: 0
        transformOrigin: Item.TopLeft
        rotation: Math.atan2(dy, dx) * 180 / Math.PI

        Rectangle{

            readonly property real stroke: line.thickness + 2 * line.edgeWidth
            visible: line.edgeWidth > 0 && hud.outlineOpacity > 0
            x: -stroke / 2
            y: -stroke / 2
            width: line.length + stroke
            height: stroke
            radius: stroke / 2
            color: hud.alphaColor(hud.edgeColor, hud.outlineOpacity)
            antialiasing: true

        }

        Rectangle{

            x: -line.thickness / 2
            y: -line.thickness / 2
            width: line.length + line.thickness
            height: line.thickness
            radius: line.thickness / 2
            color: hud.alphaColor(line.foreground, line.foregroundOpacity)
            antialiasing: true

        }

    }

    component HudPath: Shape{

        id: shape
        property string pathData
        property real thickness: hud.hudLineWidth

        ShapePath{

            fillColor: "transparent"
            strokeColor: hud.outlineWidth > 0
                         ? hud.alphaColor(hud.edgeColor, hud.outlineOpacity)
                         : "transparent"
            strokeWidth: shape.thickness + 2 * Math.max(0, hud.outlineWidth)
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg{

                path: shape.pathData

            }

        }

        ShapePath{

            fillColor: "transparent"
            strokeColor: hud.alphaColor(hud.foregroundColor, hud.hudOpacity)
            strokeWidth: shape.thickness
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg{

                path: shape.pathData

            }

        }

    }

    component HudLabel: Text{

        property real centerX: 0
        property real baselineY: 0
        x: centerX - implicitWidth / 2
        y: baselineY - baselineOffset
        font.family: defaultFont.font.family
        font.pixelSize: 16
        textFormat: Text.PlainText
        color: hud.alphaColor(hud.foregroundColor, hud.hudOpacity)
        style: hud.outlineWidth > 0 && hud.outlineOpacity > 0
               ? Text.Outline : Text.Normal
        styleColor: hud.alphaColor(hud.edgeColor, hud.outlineOpacity)

    }

    component Tape: Item{

        id: tape
        property real value: NaN
        property real step: 5
        property real pixelsPerUnit: 10
        property int side: -1
        property string readout
        readonly property real base: Number.isFinite(value)
                                     ? Math.round(value / step) * step : 0
        readonly property real scaleCenterY: hud.height * 0.25 + 22
        clip: true

        Item{

            x: tape.width / 2
            y: tape.scaleCenterY
            visible: Number.isFinite(tape.value)

            Repeater{

                model: 7
                delegate: Item{

                    id: tick
                    required property int index
                    readonly property real tickValue: tape.base + (index - 3) * tape.step
                    y: Number.isFinite(tape.value) ? (tape.value - tickValue) * tape.pixelsPerUnit : 0
                    visible: Math.abs(y) <= hud.height * 0.20

                    HudLine{

                        dx: tape.side * 12

                    }

                    HudLabel{

                        centerX: tape.side * 37
                        baselineY: 5
                        text: tick.tickValue.toFixed(0)

                    }

                }

            }

        }

        HudLine{

            x: tape.width / 2 - 14
            y: tape.scaleCenterY
            dx: 28

        }

        HudLabel{

            centerX: tape.width / 2
            baselineY: 22
            text: tape.readout

        }

    }

    Instrument{

        name: "Artificial Horizon"
        description: "Pitch ladder and roll-relative horizon with heading marks."
        x: hud.width * 0.25; y: hud.height * 0.10
        width: hud.width * 0.50; height: hud.height * 0.80
        z: 0

        Item{

            anchors.fill: parent
            clip: true
            visible: Number.isFinite(hud.displayRoll) && Number.isFinite(telemetry.pitch_rad)

            Item{

                x: parent.width / 2
                y: parent.height / 2
                transformOrigin: Item.TopLeft
                rotation: Number.isFinite(hud.displayRoll) ? -hud.displayRoll * 180 / Math.PI : 0

                Item{

                    y: Number.isFinite(telemetry.pitch_rad) ? telemetry.pitch_rad * hud.pixelsPerRadian : 0

                    HudLine{

                        x: -hud.width * 0.24
                        dx: hud.width * 0.48

                    }

                    Item{

                        id: horizonHeading
                        visible: hud.headingOnHorizon && Number.isFinite(telemetry.heading_deg)
                        readonly property real heading: Number.isFinite(telemetry.heading_deg)
                                                        ? telemetry.heading_deg : 0
                        readonly property real base: Math.round(heading / 15) * 15

                        Repeater{

                            model: 11
                            delegate: Item{

                                id: headingTick
                                required property int index
                                readonly property real angle: horizonHeading.base + (index - 5) * 15
                                readonly property bool major: angle % 30 === 0
                                readonly property real tickHeight: major
                                    ? hud.horizonHeadingTickHeight : hud.horizonHeadingMinorTickHeight
                                x: (angle - horizonHeading.heading) * hud.width * hud.horizonHeadingSpacing
                                visible: Math.abs(x) <= hud.width * 0.24 - 10

                                HudLine{

                                    dy: -headingTick.tickHeight
                                    thickness: hud.horizonHeadingTickWidth

                                }

                                HudLabel{

                                    visible: headingTick.major
                                    font.pixelSize: 11
                                    baselineY: -headingTick.tickHeight - 4
                                    text:{

                                        const tens = hud.normalizeHeading(headingTick.angle) / 10
                                        return (tens < 10 ? "0" : "") + String(tens)

                                    }

                                }

                            }

                        }

                        HudLine{

                            x: -hud.horizonHeadingPointerSize
                            y: hud.horizonHeadingPointerSize + 3
                            dx: hud.horizonHeadingPointerSize
                            dy: -hud.horizonHeadingPointerSize
                            thickness: hud.horizonHeadingTickWidth

                        }

                        HudLine{

                            y: 3
                            dx: hud.horizonHeadingPointerSize
                            dy: hud.horizonHeadingPointerSize
                            thickness: hud.horizonHeadingTickWidth

                        }

                    }

                    Repeater{

                        model: [-75, -60, -45, -30, -15, 15, 30, 45, 60, 75]
                        delegate: Item{

                            id: rung
                            required property int modelData
                            readonly property real inner: Math.max(0, hud.pitchLadderInnerGap)
                            readonly property real outer: inner + 50
                            readonly property real hook: (modelData > 0 ? 1 : -1) * hud.pitchLadderHookHeight
                            y: -modelData * Math.PI / 180 * hud.pixelsPerRadian

                            Repeater{

                                model: [-1, 1]
                                delegate: Item{

                                    id: wing
                                    required property int modelData
                                    readonly property int side: modelData

                                    HudLine{

                                        visible: rung.modelData > 0
                                        x: wing.side * rung.inner
                                        dx: wing.side * 50
                                        thickness: hud.pitchLadderLineWidth

                                    }

                                    Repeater{

                                        model: rung.modelData < 0 ? 3 : 0
                                        delegate: HudLine{

                                            required property int index
                                            readonly property real dash: (50 - 2 * 6) / 3
                                            x: wing.side * (rung.inner + index * (dash + 6))
                                            dx: wing.side * dash
                                            thickness: hud.pitchLadderLineWidth

                                        }

                                    }

                                    HudLine{

                                        x: wing.side * rung.outer
                                        dy: rung.hook
                                        thickness: hud.pitchLadderLineWidth

                                    }

                                    HudLabel{

                                        visible: rung.modelData % hud.pitchLabelStepDeg === 0
                                        centerX: wing.side * (rung.outer + 20)
                                        baselineY: 5
                                        font.pixelSize: 13
                                        text: String(rung.modelData)

                                    }

                                }

                            }

                        }

                    }

                    Repeater{

                        model: [-90, 90]
                        delegate: Item{

                            id: pole
                            required property int modelData
                            readonly property real radius: hud.pitchPoleRadius
                            readonly property real cross: radius * 0.65
                            y: -modelData * Math.PI / 180 * hud.pixelsPerRadian

                            HudPath{

                                x: -pole.radius
                                y: -pole.radius
                                width: 2 * pole.radius
                                height: width
                                thickness: hud.pitchLadderLineWidth
                                pathData:{

                                    const r = pole.radius
                                    return "M " + r + " 0 A " + r + " " + r + " 0 1 1 "
                                           + r + " " + (2 * r) + " A " + r + " " + r
                                           + " 0 1 1 " + r + " 0 Z"

                                }

                            }

                            HudLine{

                                visible: pole.modelData < 0
                                x: -pole.cross; y: -pole.cross
                                dx: 2 * pole.cross; dy: 2 * pole.cross
                                thickness: hud.pitchLadderLineWidth

                            }

                            HudLine{

                                visible: pole.modelData < 0
                                x: -pole.cross; y: pole.cross
                                dx: 2 * pole.cross; dy: -2 * pole.cross
                                thickness: hud.pitchLadderLineWidth

                            }

                            HudLabel{

                                centerX: -pole.radius - 22
                                baselineY: 5
                                font.pixelSize: 13
                                text: pole.modelData > 0 ? "+90" : "-90"

                            }

                            HudLabel{

                                centerX: pole.radius + 22
                                baselineY: 5
                                font.pixelSize: 13
                                text: pole.modelData > 0 ? "+90" : "-90"

                            }

                        }

                    }

                }

            }

        }

    }

    Instrument{

        name: "Aircraft Symbol"
        description: "Fixed aircraft reference symbol."
        x: hud.width / 2 - 84; y: hud.height / 2 - 12
        width: 168; height: 30; z: 1
        clip: true
        HudPath{

            anchors.fill: parent
            pathData: "M 9 12 L 77 12 L 84 19 L 91 12 L 159 12"

        }

    }

    Instrument{

        name: "Airspeed"
        description: "Moving airspeed scale and numerical airspeed."
        x: hud.width * 0.16 - 100; y: hud.height * 0.25 - 22
        width: 200; height: hud.height * 0.45 + 34; z: 2
        Tape{

            anchors.fill: parent
            value: telemetry.airspeed_m_s
            step: 5
            pixelsPerUnit: 10
            side: -1
            readout: "SPD " + hud.formatNumber(value, 1) + " m/s"

        }

    }

    Instrument{

        name: "Altitude"
        description: "Moving altitude scale and MSL altitude."
        x: hud.width * 0.84 - 100; y: hud.height * 0.25 - 22
        width: 200; height: hud.height * 0.45 + 34; z: 3
        Tape{

            anchors.fill: parent
            value: telemetry.altitude_msl_m
            step: 20
            pixelsPerUnit: 2.5
            side: 1
            readout: "ALT " + hud.formatNumber(value, 0) + " m"

        }

    }

    Instrument{

        id: headingInstrument
        name: "Heading"
        description: "Heading readout and optional top heading tape."
        x: hud.width / 2 - Math.max(100, hud.width * 0.22)
        y: hud.height * 0.12 - 42
        width: Math.max(200, hud.width * 0.44); height: 90; z: 4
        clip: true
        readonly property real heading: telemetry.heading_deg
        readonly property real base: Number.isFinite(heading) ? Math.round(heading / 15) * 15 : 0

        Item{

            x: headingInstrument.width / 2
            y: 42
            visible: !hud.headingOnHorizon && Number.isFinite(headingInstrument.heading)
            Repeater{

                model: 7
                delegate: Item{

                    id: topTick
                    required property int index
                    readonly property real angle: headingInstrument.base + (index - 3) * 15
                    x: Number.isFinite(headingInstrument.heading)
                       ? (angle - headingInstrument.heading) * hud.width * 0.004 : 0
                    HudLine{

                        dy: 12

                    }

                    HudLabel{

                        baselineY: 30
                        text: String(hud.normalizeHeading(topTick.angle))

                    }

                }

            }

        }

        HudLine{

            visible: !hud.headingOnHorizon
            x: headingInstrument.width / 2
            y: 30
            dy: 52

        }

        HudLabel{

            centerX: headingInstrument.width / 2
            baselineY: 22
            text: "HDG " + hud.formatNumber(headingInstrument.heading, 0) + "°"

        }

    }

    Instrument{

        id: vsi
        name: "Vertical Speed"
        description: "Vertical speed indicator and readout."
        x: hud.width * 0.92 - 80; y: hud.height / 2 - 66
        width: 160; height: 198; z: 5
        clip: true
        readonly property real climb: telemetry.vertical_speed_m_s
        readonly property real shift: Number.isFinite(climb)
                                      ? Math.max(-55, Math.min(55, -climb * 12)) : 0
        HudLine{

            x: 80
            y: 11
            dy: 110

        }

        HudLine{

            x: 70
            y: 66
            dx: 20

        }

        HudLine{

            x: 66
            y: 66 + vsi.shift
            dx: 28

        }

        HudLabel{

            centerX: 80
            baselineY: 186
            text: "V/S " + hud.formatNumber(vsi.climb, 1)

        }

    }

    Instrument{

        name: "Link Status"
        description: "Displays NO LINK when telemetry is unavailable."
        x: hud.width / 2 - 70; y: hud.height * 0.985 - 22
        width: 140; height: 26; z: 6
        clip: true
        HudLabel{

            visible: !telemetry.link_connected
            centerX: 70
            baselineY: 22
            text: "NO LINK"

        }

    }

}
