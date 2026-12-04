import QtQuick
import UAVHUD 1.0

Item{

    Instrument{

        name: "Anchored group"
        description: "Group containing a nested instrument."
        width: 160; height: 110
        anchors.centerIn: parent
        z: 1
        Rectangle{

            anchors.fill: parent
            color: "#3355aa"
            opacity: 0.8

        }

        Instrument{

            name: "Nested child"
            description: "Parent-relative position; telemetry rotation."
            x: 20; y: 20; width: 65; height: 35
            Rectangle{

                anchors.fill: parent
                color: "green"
                rotation: isNaN(telemetry.roll_rad) ? 0 : telemetry.roll_rad * 180 / Math.PI

            }

        }

        Text{

            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            text: "Anchored group"
            color: "white"

        }

    }

    Instrument{

        name: "Overlap"
        description: "Change layer order against Anchored group."
        width: 100; height: 70; x: parent.width / 2; y: parent.height / 2; z: 0
        Rectangle{

            anchors.fill: parent
            color: "#b04444"

        }

        Text{

            anchors.centerIn: parent
            text: "Overlap"
            color: "white"

        }

    }

    Instrument{

        name: "Animation"
        description: "Examples of QML animations."
        width: 150; height: 65; x: 20; y: 20
        Text{

            text: "Animation"
            color: "white"

        }

        Rectangle{

            y: 28; width: 25; height: 25; color: "orange"
            NumberAnimation on x{

                from: 0
                to: 100
                duration: 1000
                loops: Animation.Infinite

            }

            RotationAnimation on rotation{

                from: 0
                to: 360
                duration: 1000
                loops: Animation.Infinite

            }

        }

    }

    Instrument{

        name: "Animator test"
        description: "Example of a scene-graph animation."
        x: 20; y: 120; width: 100; height: 40
        Rectangle{

            width: 30; height: 30; color: "cyan"
            RotationAnimator on rotation{

                from: 0
                to: 360
                duration: 1000
                loops: Animation.Infinite

            }

        }

    }

}
