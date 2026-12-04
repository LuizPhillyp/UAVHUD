import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as NativeDialogs

Item{

    id: interfaceRoot
    Component.onCompleted:{

        const video = configuration.lastVideoConnection()
        if (video.type === "rtsp"){

            endpoint.text = video.url
            videoPanel.updateFields()
            videoPanel.urlEdited = false

        }

        const telemetry = configuration.lastTelemetryConnection()
        if (telemetry.type === "UDP"){

            telemetrySource.currentIndex = 1
            udpPort.text = String(telemetry.port)

        } else if (telemetry.type === "TCP"){

            telemetrySource.currentIndex = 2
            telemetryAddress.setAddress(telemetry.address)
            tcpPort.text = String(telemetry.port)

        } else if (telemetry.type === "Serial"){

            telemetrySource.currentIndex = 0
            serialDevice.text = telemetry.device
            const index = serialBaud.find(String(telemetry.baud))
            if (index >= 0){

                serialBaud.currentIndex = index

            }

        }

    }

    component IPv4Field: TextField{

        id: root
        selectByMouse: true
        inputMethodHints: Qt.ImhPreferNumbers
        signal addressEdited()

        validator: RegularExpressionValidator{

            regularExpression: /^(?:(?:[0-9]{0,2}|[01][0-9]{2}|2[0-4][0-9]|25[0-5])\.){0,3}(?:[0-9]{0,2}|[01][0-9]{2}|2[0-4][0-9]|25[0-5])$/

        }

        property string previousText: ""
        property bool automaticDot: false

        function setAddress(value){

            text = value
            previousText = text
            automaticDot = false

        }

        function address(commit){

            if (!/[0-9]/.test(text)){

                return ""

            }

            let parts = text.split(".")
            if (!commit && (parts.length !== 4 || parts.some(function(part){

                return part === ""
            }))){

                return ""

            }

            while (parts.length < 4){

                parts.push("")

            }

            let result = parts.map(function(part){

                return String(Number(part))

            }).join(".")
            if (commit){

                setAddress(result)

            }

            return result

        }

        function validAddressText(value){

            let parts = value.split(".")
            return parts.length <= 4 && parts.every(function(part){

                return /^[0-9]{0,3}$/.test(part) && Number(part) <= 255

            })

        }

        function digitEdit(value, position, digit){

            let before = value.slice(0, position)
            let after = value.slice(position)
            let parts = before.split(".")
            let octet = parts[parts.length - 1]

            if (after !== "" && !after.startsWith(".")){

                return null

            }

            if (octet.length === 3 || Number(octet + digit) > 255){

                if (parts.length >= 4){

                    return null

                }

                let tail = after.startsWith(".") ? after.slice(1) : after
                let candidate = before + "." + digit + tail
                if (!validAddressText(candidate)){

                    return null

                }

                return { value: candidate, position: position + 2 }

            }

            return null

        }

        Keys.onPressed: function(event){

            if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)){

                return

            }

            if (selectionStart !== selectionEnd){

                return

            }

            if (/^[0-9]$/.test(event.text)){

                let edit = digitEdit(text, cursorPosition, event.text)
                if (edit !== null){

                    text = edit.value
                    cursorPosition = edit.position
                    previousText = text
                    automaticDot = false
                    addressEdited()
                    event.accepted = true

                }

            } else if (event.key === Qt.Key_Backspace && cursorPosition > 0 &&
                       text[cursorPosition - 1] === "."){

                let candidate = text.slice(0, cursorPosition - 1) + text.slice(cursorPosition)
                if (!validAddressText(candidate)){

                    cursorPosition -= 1
                    event.accepted = true

                }

            }

        }

        onTextEdited:{

            let appended = cursorPosition === text.length &&
                           text.length === previousText.length + 1 &&
                           text.indexOf(previousText) === 0
            if (automaticDot && appended && text.endsWith("..")){

                text = previousText
                cursorPosition = text.length
                return

            }

            automaticDot = false
            let parts = text.split(".")
            let octet = parts[parts.length - 1]

            if (appended && parts.length < 4 && octet !== "" &&
                (octet.length === 3 || Number(octet) > 25)){

                text += "."
                cursorPosition = text.length
                automaticDot = true

            }
            previousText = text
            addressEdited()

        }

    }

    component PortField: TextField{

        inputMethodHints: Qt.ImhDigitsOnly
        selectByMouse: true
        validator: IntValidator{

            bottom: 1
            top: 65535

        }

    }

    Pane{

        anchors.fill: parent
        anchors.margins: 16

        background.opacity: 0.8

        ColumnLayout{

            anchors.fill: parent
            spacing: 8

            Label{

                text: "UAVHUD Configuration"

            }

            TabBar{

                id: tabs
                Layout.alignment: Qt.AlignLeft
                Layout.fillWidth: true
                Layout.maximumWidth: 500
                TabButton{

                    text: "Video"

                }

                TabButton{

                    text: "Telemetry"

                }

                TabButton{

                    text: "HUD"

                }

            }

            StackLayout{

                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: tabs.currentIndex

                ColumnLayout{

                    spacing: 6
                    RowLayout{

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        ScrollView{

                            id: videoScroll
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredWidth: 500
                            Layout.minimumWidth: 230
                            contentWidth: availableWidth
                            clip: true
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                            ColumnLayout{

                                id: videoPanel
                                width: videoScroll.availableWidth
                                spacing: 8

                                property bool urlEdited: false
                                property string inputError: ""
                                readonly property bool networkRunning:
                                    configuration.networkVideoSelected &&
                                    (configuration.videoStatus === "Connecting" ||
                                     configuration.videoStatus === "Active")

                                function effectiveAddress(commit){

                                    return ipAddress.text === "" ? ipAddress.placeholderText
                                                                 : ipAddress.address(commit)

                                }

                                function updateURL(){

                                    urlEdited = false
                                    inputError = ""
                                    endpoint.text = configuration.makeRTSPUrl(
                                        effectiveAddress(false), port.text, stream.text)

                                }

                                function updateFields(){

                                    urlEdited = true
                                    inputError = ""
                                    let parsed = configuration.parseRTSPUrl(endpoint.text)
                                    if (parsed.valid){

                                        ipAddress.setAddress(parsed.address)
                                        port.text = parsed.port
                                        stream.text = parsed.stream

                                    }

                                }

                                GridLayout{

                                    columns: 2
                                    Layout.alignment: Qt.AlignLeft
                                    Layout.fillWidth: true
                                    Layout.maximumWidth: 500

                                    Label{

                                        text: "Source"

                                    }

                                    ComboBox{

                                        Layout.fillWidth: true
                                        model: configuration.videoDevices
                                        currentIndex: configuration.selectedVideoDevice < 0
                                                      ? count - 1 : configuration.selectedVideoDevice
                                        displayText: configuration.networkVideoSelected ? "Network"
                                                     : configuration.selectedVideoDevice < 0
                                                       ? "Select source" : currentText
                                        onActivated: function(index){

                                            configuration.selectVideoDevice(index === count - 1 ? -1 : index)
                                            videoPanel.inputError = ""

                                        }

                                    }

                                    Button{

                                        Layout.columnSpan: 2
                                        visible: !configuration.networkVideoSelected &&
                                                 configuration.selectedVideoDevice >= 0 &&
                                                 configuration.videoStatus !== "Active" &&
                                                 configuration.videoStatus !== "Connecting"
                                        text: "Start selected camera"
                                        onClicked: configuration.selectVideoDevice(configuration.selectedVideoDevice)

                                    }

                                    Label{

                                        text: "NETWORK"

                                        Layout.columnSpan: 2
                                        Layout.topMargin: 8

                                    }

                                    Label{

                                        text: "Transmission"

                                    }

                                    ComboBox{

                                        Layout.fillWidth: true
                                        model: ["RTSP"]
                                        enabled: !videoPanel.networkRunning

                                    }

                                    Label{

                                        text: "IP address"

                                    }

                                    IPv4Field{

                                        id: ipAddress
                                        Layout.fillWidth: true
                                        placeholderText: "127.0.0.1"
                                        enabled: !videoPanel.networkRunning
                                        onAddressEdited: videoPanel.updateURL()

                                    }

                                    Label{

                                        text: "Port"

                                    }

                                    PortField{

                                        id: port
                                        Layout.fillWidth: true
                                        placeholderText: "554"
                                        enabled: !videoPanel.networkRunning
                                        onTextEdited: videoPanel.updateURL()

                                    }

                                    Label{

                                        text: "Stream"

                                    }

                                    TextField{

                                        id: stream
                                        Layout.fillWidth: true
                                        enabled: !videoPanel.networkRunning
                                        selectByMouse: true
                                        onTextEdited: videoPanel.updateURL()

                                    }

                                    Label{

                                        text: "URL"

                                    }

                                    TextField{

                                        id: endpoint
                                        Layout.fillWidth: true
                                        enabled: !videoPanel.networkRunning
                                        placeholderText: "rtsp://127.0.0.1"
                                        selectByMouse: true
                                        onTextEdited: videoPanel.updateFields()

                                    }

                                    Item{

                                        Layout.preferredWidth: 1

                                    }

                                    Button{

                                        text: videoPanel.networkRunning ? "Disconnect" : "Connect"
                                        onClicked:{

                                            videoPanel.inputError = ""
                                            if (videoPanel.networkRunning){

                                                configuration.disconnectVideo()
                                                return

                                            }

                                            if (!videoPanel.urlEdited || endpoint.text === ""){

                                                endpoint.text = configuration.makeRTSPUrl(
                                                    videoPanel.effectiveAddress(true), port.text, stream.text)

                                            }

                                            let parsed = configuration.parseRTSPUrl(endpoint.text)
                                            if (!parsed.valid){

                                                videoPanel.inputError = "Enter a valid RTSP IPv4 endpoint."
                                                return

                                            }

                                            if (ipAddress.text !== "" || parsed.address !== ipAddress.placeholderText){

                                                ipAddress.setAddress(parsed.address)

                                            }
                                            port.text = parsed.port
                                            stream.text = parsed.stream
                                            endpoint.text = parsed.url
                                            videoPanel.urlEdited = false
                                            if (!configuration.connectRTSP(endpoint.text)){

                                                videoPanel.inputError = "Failed to start RTSP reception."

                                            }

                                        }

                                    }

                                    Label{

                                        Layout.columnSpan: 2
                                        Layout.fillWidth: true
                                        visible: videoPanel.inputError !== ""
                                        text: videoPanel.inputError

                                        wrapMode: Text.WordWrap

                                    }

                                    Label{

                                        text: "STREAM"

                                        Layout.columnSpan: 2
                                        Layout.topMargin: 8

                                    }

                                    Label{

                                        text: "Encoding"

                                    }

                                    ComboBox{

                                        Layout.fillWidth: true
                                        model: configuration.videoFormats
                                        currentIndex: configuration.selectedVideoFormat
                                        enabled: !configuration.networkVideoSelected &&
                                                 configuration.videoStatus === "Active" && count > 0
                                        onActivated: function(index){

                                            configuration.selectVideoFormat(index)

                                        }

                                    }

                                    Label{

                                        text: "Resolution"

                                    }

                                    ComboBox{

                                        Layout.fillWidth: true
                                        model: configuration.videoResolutions
                                        currentIndex: configuration.selectedVideoResolution
                                        enabled: !configuration.networkVideoSelected &&
                                                 configuration.videoStatus === "Active" && count > 0
                                        onActivated: function(index){

                                            configuration.selectVideoResolution(index)

                                        }

                                    }

                                    Label{

                                        text: "Framerate"

                                    }

                                    ComboBox{

                                        Layout.fillWidth: true
                                        model: configuration.videoFrameRates
                                        currentIndex: configuration.selectedVideoFrameRate
                                        enabled: !configuration.networkVideoSelected &&
                                                 configuration.videoStatus === "Active" && count > 0
                                        onActivated: function(index){

                                            configuration.selectVideoFrameRate(index)

                                        }

                                    }

                                    Label{

                                        text: "Status"

                                    }

                                    Label{

                                        text: configuration.videoStatus

                                    }

                                }

                            }

                        }

                    }

                }

                ColumnLayout{

                    spacing: 6
                    RowLayout{

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        ScrollView{

                            id: telemetryScroll
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredWidth: 500
                            Layout.minimumWidth: 220
                            contentWidth: availableWidth
                            clip: true
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                            ColumnLayout{

                                width: telemetryScroll.availableWidth
                                spacing: 8

                                GridLayout{

                                    id: telemetryPanel
                                    columns: 2
                                    Layout.alignment: Qt.AlignLeft
                                    Layout.fillWidth: true
                                    Layout.maximumWidth: 500

                                    property string inputError: ""
                                    readonly property bool running: configuration.telemetryRunning
                                    readonly property bool busy: configuration.telemetryBusy
                                    readonly property bool editable: !running && !busy
                                    readonly property bool udp: telemetrySource.currentIndex === 1
                                    readonly property bool tcp: telemetrySource.currentIndex === 2
                                    readonly property bool serial: telemetrySource.currentIndex === 0

                                    Label{

                                        text: "Source"

                                    }

                                    ComboBox{

                                        id: telemetrySource
                                        Layout.fillWidth: true
                                        model: ["Serial", "UDP", "TCP"]
                                        currentIndex: 0
                                        enabled: telemetryPanel.editable
                                        onActivated: telemetryPanel.inputError = ""

                                    }

                                    Label{

                                        text: "Local port"
                                        visible: telemetryPanel.udp

                                    }

                                    PortField{

                                        id: udpPort
                                        Layout.fillWidth: true
                                        visible: telemetryPanel.udp
                                        enabled: telemetryPanel.editable
                                        placeholderText: "14550"

                                    }

                                    Label{

                                        text: "IP address"
                                        visible: telemetryPanel.tcp

                                    }

                                    IPv4Field{

                                        id: telemetryAddress
                                        Layout.fillWidth: true
                                        visible: telemetryPanel.tcp
                                        enabled: telemetryPanel.editable
                                        placeholderText: "127.0.0.1"

                                    }

                                    Label{

                                        text: "Remote port"
                                        visible: telemetryPanel.tcp

                                    }

                                    PortField{

                                        id: tcpPort
                                        Layout.fillWidth: true
                                        visible: telemetryPanel.tcp
                                        enabled: telemetryPanel.editable
                                        placeholderText: "5760"

                                    }

                                    Label{

                                        text: "Device"
                                        visible: telemetryPanel.serial

                                    }

                                    TextField{

                                        id: serialDevice
                                        Layout.fillWidth: true
                                        visible: telemetryPanel.serial
                                        enabled: telemetryPanel.editable
                                        selectByMouse: true
                                        placeholderText: Qt.platform.os === "windows"
                                                         ? "COM3" : "/dev/ttyUSB0"

                                    }

                                    Label{

                                        text: "Baud rate"
                                        visible: telemetryPanel.serial

                                    }

                                    ComboBox{

                                        id: serialBaud
                                        Layout.fillWidth: true
                                        visible: telemetryPanel.serial
                                        enabled: telemetryPanel.editable
                                        model: ["9600", "19200", "38400", "57600", "115200",
                                                "230400", "460800", "921600"]
                                        currentIndex: 3

                                    }

                                    Item{

                                        Layout.preferredWidth: 1

                                    }

                                    Button{

                                        enabled: !telemetryPanel.busy
                                        text: telemetryPanel.running
                                              ? (telemetryPanel.udp ? "Stop" : "Disconnect")
                                              : (telemetryPanel.udp ? "Start" : "Connect")
                                        onClicked:{

                                            telemetryPanel.inputError = ""
                                            if (telemetryPanel.running){

                                                configuration.disconnectTelemetry()
                                                return

                                            }

                                            let queued = false
                                            if (telemetryPanel.udp){

                                                if (udpPort.text !== "" && !udpPort.acceptableInput){

                                                    telemetryPanel.inputError = "Enter a valid local port."
                                                    return

                                                }
                                                queued = configuration.connectTelemetryUDP(
                                                    Number(udpPort.text === "" ? udpPort.placeholderText : udpPort.text))

                                            } else if (telemetryPanel.tcp){

                                                let address = telemetryAddress.text === ""
                                                              ? telemetryAddress.placeholderText
                                                              : telemetryAddress.address(false)
                                                if (address === "" || (tcpPort.text !== "" && !tcpPort.acceptableInput)){

                                                    telemetryPanel.inputError = "Enter a complete IPv4 address and port."
                                                    return

                                                }

                                                if (telemetryAddress.text !== ""){

                                                    telemetryAddress.setAddress(address)

                                                }
                                                queued = configuration.connectTelemetryTCP(
                                                    address, Number(tcpPort.text === "" ? tcpPort.placeholderText : tcpPort.text))

                                            } else if (telemetryPanel.serial){

                                                if (serialDevice.text.trim() === ""){

                                                    telemetryPanel.inputError = "Enter a serial device name."
                                                    return

                                                }
                                                queued = configuration.connectTelemetrySerial(
                                                    serialDevice.text, Number(serialBaud.currentText))

                                            }

                                            if (!queued){

                                                telemetryPanel.inputError = "Could not start telemetry acquisition."

                                            }

                                        }

                                    }

                                    Label{

                                        text: "Status"

                                    }

                                    Label{

                                        text: configuration.telemetryStatus

                                    }

                                    Label{

                                        Layout.columnSpan: 2
                                        Layout.fillWidth: true
                                        visible: telemetryPanel.inputError !== "" ||
                                                 configuration.telemetryStatus === "Error"
                                        text: telemetryPanel.inputError !== "" ? telemetryPanel.inputError
                                              : "Acquisition failed. See the terminal for details."

                                        wrapMode: Text.WordWrap

                                    }

                                }

                            }

                        }

                    }

                }

                ColumnLayout{

                    id: hudPanel
                    spacing: 6
                    property string selectedInstrument: ""
                    readonly property var selected:{

                        let rows = hudManager.instruments
                        for (let index = 0; index < rows.length; ++index){

                            if (rows[index].name === selectedInstrument){

                                return rows[index]

                            }

                        }

                        return null

                    }

                    RowLayout{

                        Layout.fillWidth: true
                        Label{

                            text: "Project"

                        }

                        ComboBox{

                            id: projectSelector
                            Layout.fillWidth: true
                            model: hudManager.projects
                            currentIndex: hudManager.projects.indexOf(hudManager.selectedProject)
                            onActivated: function(index){

                                if (hudManager.selectProject(textAt(index))){

                                    hudPanel.selectedInstrument = ""

                                }
                                currentIndex = Qt.binding(function(){

                                    return hudManager.projects.indexOf(hudManager.selectedProject)

                                })

                            }

                        }

                        Button{

                            text: "Import"
                            onClicked: importDialog.open()

                        }

                    }

                    NativeDialogs.FolderDialog{

                        id: importDialog
                        title: "Import trusted HUD project directory"
                        parentWindow: applicationWindow
                        onAccepted:{

                            if (hudManager.importProject(selectedFolder)){

                                hudPanel.selectedInstrument = ""

                            }

                        }

                    }

                    Label{

                        Layout.fillWidth: true
                        visible: hudManager.layoutDamaged
                        text: "Invalid layout.json: correct or remove the file and select the project again."

                        wrapMode: Text.WordWrap

                    }

                    RowLayout{

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        ColumnLayout{

                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredWidth: 230
                            Label{

                                text: "Instruments"

                            }

                            ListView{

                                id: instrumentList
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                model: hudManager.instruments
                                ScrollBar.vertical: ScrollBar{
                                }
                                delegate: ItemDelegate{

                                    required property var modelData
                                    width: instrumentList.width
                                    text: modelData.name
                                    leftPadding: rightPadding + modelData.depth * 16
                                    highlighted: hudPanel.selectedInstrument === modelData.name
                                    opacity: modelData.shown ? 1 : 0.5
                                    onClicked: hudPanel.selectedInstrument = modelData.name

                                }

                            }

                            RowLayout{

                                Button{

                                    text: "▲"
                                    enabled: !hudManager.layoutDamaged && hudPanel.selected !== null && hudPanel.selected.canUp
                                    onClicked: hudManager.moveLayer(hudPanel.selectedInstrument, -1)

                                }

                                Button{

                                    text: "▼"
                                    enabled: !hudManager.layoutDamaged && hudPanel.selected !== null && hudPanel.selected.canDown
                                    onClicked: hudManager.moveLayer(hudPanel.selectedInstrument, 1)

                                }

                            }

                        }

                        ToolSeparator{

                            orientation: Qt.Vertical
                            Layout.fillHeight: true

                        }

                        ColumnLayout{

                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredWidth: 230
                            Label{

                                Layout.fillWidth: true
                                text: hudPanel.selected ? hudPanel.selected.name : "Select an instrument"

                                wrapMode: Text.WordWrap

                            }

                            ScrollView{

                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                contentWidth: availableWidth
                                Label{

                                    width: parent.width
                                    text: hudPanel.selected ? hudPanel.selected.description : ""

                                    wrapMode: Text.WordWrap

                                }

                            }

                            Button{

                                visible: hudPanel.selected !== null
                                enabled: !hudManager.layoutDamaged && hudPanel.selected !== null && hudPanel.selected.parentShown
                                text: hudPanel.selected && hudPanel.selected.shown ? "Hide" : "Show"
                                onClicked: hudManager.toggleVisible(hudPanel.selectedInstrument)

                            }

                        }

                    }

                }

            }

            Label{

                text: "M: Close menu"

            }

        }

    }

}
