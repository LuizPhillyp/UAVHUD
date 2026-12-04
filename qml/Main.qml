import QtQuick
import QtQuick.Controls

Item{

    id: root
    anchors.fill: parent
    property bool menuOpen: false
    Keys.onPressed: function(event){

        if (event.key === Qt.Key_M && !event.isAutoRepeat){

            root.menuOpen = !root.menuOpen
            event.accepted = true

        }

    }

    Item{

        objectName: "hudContainer"
        anchors.fill: parent
        z: 0

    }

    Text{

        anchors.centerIn: parent
        z: -1
        visible: configuration.videoStatus !== "Active"
        text: "NO VIDEO"
        color: "white"

    }

    Interface{

        anchors.fill: parent
        z: 1
        visible: root.menuOpen
        onVisibleChanged: if (visible){

            configuration.refreshVideoDevices()
            hudManager.refresh()

        }

    }

    Dialog{

        id: errorDialog
        parent: root
        anchors.centerIn: parent
        width: Math.min(root.width - 32, 480)
        title: "HUD project"
        modal: true
        standardButtons: Dialog.Ok
        contentItem: Label{

            text: hudManager.error
            wrapMode: Text.Wrap

        }
        onClosed: hudManager.clearError()

    }

    Connections{

        target: hudManager
        function onErrorChanged(){

            if (hudManager.error !== ""){

                errorDialog.open()

            }

        }

    }

}
