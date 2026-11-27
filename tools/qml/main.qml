import QtQuick 2.12
import QtQuick.Controls 2.5
import QtQuick.Controls.Material 2.5
import QtQuick.Layouts 1.12
import QtQuick.Window 2.12

ApplicationWindow {
    id: win
    visible: true
    width: Math.min(Screen.desktopAvailableWidth, 1540)
    height: Math.min(Screen.desktopAvailableHeight, 900)
    minimumWidth: 1080
    minimumHeight: 680
    title: "ENCOS · Lunar Rover Motor Control"
    color: "#050a12"
    Material.theme: Material.Dark
    Material.accent: "#3dff6a"
    property var s: backend.qmlState()
    property int detailTab: 0
    property bool matrixOpen: false

    Timer {
        interval: 500
        running: true
        repeat: true
        onTriggered: {
            win.s = backend.qmlState()
            chart.requestPaint()
        }
    }

    function act(name) {
        backend.qmlAction(name)
        s = backend.qmlState()
    }
    function stepMotor(direction) {
        act(direction)
        position8Field.sync()
        position2Field.sync()
        position6Field.sync()
        position4Field.sync()
        speed7Field.sync()
        speed1Field.sync()
        speed5Field.sync()
        speed3Field.sync()
    }
    function arrowKeyEditing() {
        for (var item = win.activeFocusItem; item; item = item.parent) {
            if (item.arrowKeyEditor === true)
                return true
        }
        return false
    }
    function set(key, value) {
        backend.qmlSetValue(key, value)
        s = backend.qmlState()
    }
    function pillColor(ok) { return ok ? "#174d38" : "#5e292e" }

    Shortcut { sequence: "Up"; context: Qt.WindowShortcut; autoRepeat: false; enabled: !win.arrowKeyEditing(); onActivated: win.stepMotor("up") }
    Shortcut { sequence: "Down"; context: Qt.WindowShortcut; autoRepeat: false; enabled: !win.arrowKeyEditing(); onActivated: win.stepMotor("down") }
    Shortcut { sequence: "Left"; context: Qt.WindowShortcut; autoRepeat: false; enabled: !win.arrowKeyEditing(); onActivated: win.stepMotor("left") }
    Shortcut { sequence: "Right"; context: Qt.WindowShortcut; autoRepeat: false; enabled: !win.arrowKeyEditing(); onActivated: win.stepMotor("right") }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: "#030609" }
            GradientStop { position: 1; color: "#0a1527" }
        }
    }
    Canvas {
        anchors.fill: parent
        opacity: 0.35
        onPaint: {
            var c = getContext("2d")
            c.reset()
            c.strokeStyle = "rgba(61,255,106,0.07)"
            for (var x = 0; x < width; x += 40) {
                c.beginPath(); c.moveTo(x, 0); c.lineTo(x, height); c.stroke()
            }
            for (var y = 0; y < height; y += 40) {
                c.beginPath(); c.moveTo(0, y); c.lineTo(width, y); c.stroke()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "ENCOS  /  MOTOR CONTROL"
                color: "#3dff6a"
                font.pixelSize: 17
                font.bold: true
                font.letterSpacing: 2
            }
            Item { Layout.fillWidth: true }
            Text { text: s.localIp; color: "#90a9b8"; font.pixelSize: 12 }
            Button {
                text: win.visibility === Window.FullScreen ? "WINDOW" : "FULL SCREEN"
                onClicked: win.visibility = win.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
            }
            Rectangle {
                width: 130; height: 25; radius: 4
                color: pillColor(s.connected)
                Text { anchors.centerIn: parent; color: "white"; text: s.networkStatus; font.bold: true }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

            ScrollView {
                id: leftScroll
                Layout.preferredWidth: 500
                Layout.fillHeight: true
                Layout.minimumWidth: 400
                clip: true
                contentWidth: leftContent.width
                contentHeight: leftContent.implicitHeight
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                ScrollBar.vertical.policy: ScrollBar.AlwaysOn
                ColumnLayout {
                    id: leftContent
                    width: leftScroll.availableWidth
                    spacing: 10

                    Panel {
                        title: "Transport Selection"
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight
                        TabBar {
                            id: transportTabs
                            Layout.fillWidth: true
                            currentIndex: s.transport === "SocketCAN" ? 0 : s.transport === "TCP-TCP" ? 1 : 2
                            TabButton { text: "SOCKETCAN"; onClicked: win.set("transport", "SocketCAN") }
                            TabButton { text: "TCP-TCP"; onClicked: win.set("transport", "TCP-TCP") }
                            TabButton { text: "UDP-CAN"; onClicked: win.set("transport", "UDP-CAN") }
                        }
                        ColumnLayout {
                            visible: s.transport === "SocketCAN"
                            Layout.fillWidth: true
                            ValueField { label: "CAN interface"; key: "canInterface"; currentValue: s.canInterface; Layout.fillWidth: true }
                            ValueField { label: "CAN bitrate"; key: "canBitrate"; currentValue: s.canBitrate; Layout.fillWidth: true }
                            Button { text: "SET BITRATE"; onClicked: win.act("setBitrate") }
                        }
                        ColumnLayout {
                            visible: s.transport === "TCP-TCP"
                            Layout.fillWidth: true
                            ValueField { label: "Target IP"; key: "tcpHost"; currentValue: s.tcpHost; Layout.fillWidth: true }
                            ValueField { label: "Port"; key: "tcpPort"; currentValue: s.tcpPort; Layout.fillWidth: true }
                            ComboBox {
                                property bool arrowKeyEditor: true
                                Layout.fillWidth: true
                                model: s.tcpInterfaces
                                currentIndex: s.tcpInterface
                                onActivated: win.set("tcpInterface", index)
                            }
                        }
                        ColumnLayout {
                            visible: s.transport === "UDP-CAN"
                            Layout.fillWidth: true
                            ValueField { label: "Target IP"; key: "udpHost"; currentValue: s.udpHost; Layout.fillWidth: true }
                            ValueField { label: "Port"; key: "udpPort"; currentValue: s.udpPort; Layout.fillWidth: true }
                            ComboBox {
                                property bool arrowKeyEditor: true
                                Layout.fillWidth: true
                                model: s.udpInterfaces
                                currentIndex: s.udpInterface
                                onActivated: win.set("udpInterface", index)
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "STATUS"; color: "#90a9b8" }
                            Text { text: s.status; color: s.connected ? "#3dff6a" : "#ff726d"; font.bold: true }
                            Item { Layout.fillWidth: true }
                            Button { text: s.connected ? "DISCONNECT" : "CONNECT NETWORK"; onClicked: win.act("connect") }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            ValueField { label: "Send rate (ms)"; key: "sendRate"; currentValue: s.sendRate; Layout.fillWidth: true }
                            Button { text: "SET"; onClicked: win.act("setSendRate") }
                        }
                        ValueField { label: "Initial bearing (° from N)"; labelWidth: 190; key: "initialBearing"; currentValue: s.initialBearing; Layout.fillWidth: true }
                        ValueField { label: "Earth to Moon delay (t1, s)"; labelWidth: 190; key: "t1"; currentValue: s.t1; Layout.fillWidth: true }
                        ValueField { label: "Rover frame execution (t2, s)"; labelWidth: 190; key: "t2"; currentValue: s.t2; Layout.fillWidth: true }
                        ValueField { label: "Moon to Earth delay (t3, s)"; labelWidth: 190; key: "t3"; currentValue: s.t3; Layout.fillWidth: true }
                    }

                    Panel {
                        title: "Motor Commands"
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight
                        Button {
                            text: (matrixOpen ? "▾  " : "▸  ") + "PER-MOTOR COMMAND MATRIX"
                            Layout.fillWidth: true
                            onClicked: matrixOpen = !matrixOpen
                        }
                        ColumnLayout {
                            visible: matrixOpen
                            Layout.fillWidth: true
                            RowLayout {
                                Button { text: "SELECT ALL"; onClicked: win.act("selectAll") }
                                Button { text: "CLEAR ALL"; onClicked: win.act("clearAll") }
                            }
                            Repeater {
                                model: s.motors
                                delegate: ColumnLayout {
                                    id: motorRow
                                    Layout.fillWidth: true
                                    property int motorIndex: index
                                    property var motor: modelData
                                    RowLayout {
                                        Layout.fillWidth: true
                                        CheckBox {
                                            checked: motor.enabled
                                            onClicked: win.set("motor." + index + ".enabled", checked)
                                        }
                                        Text { text: "M" + motor.id; color: "#e5f3f6"; Layout.preferredWidth: 35 }
                                        ComboBox {
                                            property bool arrowKeyEditor: true
                                            model: ["spd", "pos", "cur", "tor", "stop", "set-pos", "set-id"]
                                            currentIndex: Math.max(0, model.indexOf(motor.command))
                                            onActivated: win.set("motor." + index + ".command", currentText)
                                            Layout.fillWidth: true
                                        }
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Repeater {
                                            model: 8
                                            delegate: TextField {
                                                property bool arrowKeyEditor: true
                                                Layout.preferredWidth: 44
                                                text: motor.bytes[index]
                                                color: "#e5f3f6"
                                                font.pixelSize: 11
                                                background: Rectangle { color: "#101f30"; border.color: "#315064" }
                                                onEditingFinished: win.set("motor." + motorRow.motorIndex + ".byte" + index, text)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        Text { text: "POSITION  ·  CAN 8 / 2 / 6 / 4"; color: "#3dff6a"; font.pixelSize: 11 }
                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            ValueField { id: position8Field; label: "CAN 8 POS"; key: "position8"; currentValue: s.position8; Layout.fillWidth: true }
                            ValueField { id: position2Field; label: "CAN 2 POS"; key: "position2"; currentValue: s.position2; Layout.fillWidth: true }
                            ValueField { id: position6Field; label: "CAN 6 POS"; key: "position6"; currentValue: s.position6; Layout.fillWidth: true }
                            ValueField { id: position4Field; label: "CAN 4 POS"; key: "position4"; currentValue: s.position4; Layout.fillWidth: true }
                        }
                        ValueField { label: "POS speed rpm"; key: "positionSpeed"; currentValue: s.positionSpeed; Layout.fillWidth: true }
                        ValueField { label: "POS current A"; key: "positionCurrent"; currentValue: s.positionCurrent; Layout.fillWidth: true }
                        Button { text: "SET DIRECTION"; onClicked: win.act("setDirection") }
                        Text { text: "SPEED  ·  CAN 7 / 1 / 5 / 3"; color: "#3dff6a"; font.pixelSize: 11 }
                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            ValueField { id: speed7Field; label: "CAN 7 speed"; key: "speed7"; currentValue: s.speed7; Layout.fillWidth: true }
                            ValueField { id: speed1Field; label: "CAN 1 speed"; key: "speed1"; currentValue: s.speed1; Layout.fillWidth: true }
                            ValueField { id: speed5Field; label: "CAN 5 speed"; key: "speed5"; currentValue: s.speed5; Layout.fillWidth: true }
                            ValueField { id: speed3Field; label: "CAN 3 speed"; key: "speed3"; currentValue: s.speed3; Layout.fillWidth: true }
                        }
                        ValueField { label: "Speed current A"; key: "speedCurrent"; currentValue: s.speedCurrent; Layout.fillWidth: true }
                        RowLayout {
                            Button { text: "SET SPEED"; onClicked: win.act("setSpeed") }
                            Button { text: s.calibrating ? "READING..." : "CALIBRATION"; enabled: !s.calibrating; onClicked: win.act("calibrate") }
                        }
                        GridLayout {
                            Layout.alignment: Qt.AlignHCenter
                            columns: 3
                            rowSpacing: 2
                            columnSpacing: 2
                            Button { text: "▲"; Layout.row: 0; Layout.column: 1; Layout.preferredWidth: 42; onClicked: win.stepMotor("up") }
                            Button { text: "◀"; Layout.row: 1; Layout.column: 0; Layout.preferredWidth: 42; onClicked: win.stepMotor("left") }
                            Button { text: "▶"; Layout.row: 1; Layout.column: 2; Layout.preferredWidth: 42; onClicked: win.stepMotor("right") }
                            Button { text: "▼"; Layout.row: 2; Layout.column: 1; Layout.preferredWidth: 42; onClicked: win.stepMotor("down") }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Button { text: "SEND ENABLED MOTORS"; onClicked: win.act("send") }
                            Button { text: "STOP SENDING"; onClicked: win.act("stopSending") }
                        }
                        Button {
                            text: "EMERGENCY STOP"
                            Layout.fillWidth: true
                            onClicked: win.act("emergencyStop")
                            background: Rectangle { color: "#a52b30"; radius: 4 }
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10
                Panel {
                    title: "JSON Multicast"
                    Layout.fillWidth: true
                    Layout.preferredHeight: implicitHeight
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "CMD"; color: "#3dff6a"; font.bold: true; Layout.preferredWidth: 42 }
                        ValueField { label: "IP"; labelWidth: 20; key: "jsonHost"; currentValue: s.jsonHost; Layout.fillWidth: true }
                        ValueField { label: "Port"; labelWidth: 30; key: "jsonPort"; currentValue: s.jsonPort; Layout.preferredWidth: 120 }
                        ComboBox { property bool arrowKeyEditor: true; model: ["1 Hz", "5 Hz", "10 Hz", "20 Hz"]; currentIndex: s.jsonRate; onActivated: win.set("jsonRate", index); Layout.preferredWidth: 95 }
                        Button { text: s.jsonSending ? "STOP CMD" : "START CMD"; onClicked: win.act("json") }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        ValueField { label: "Duration s"; labelWidth: 80; key: "jsonDuration"; currentValue: s.jsonDuration; Layout.preferredWidth: 200 }
                        ComboBox { property bool arrowKeyEditor: true; Layout.fillWidth: true; model: s.jsonInterfaces; currentIndex: s.jsonInterface; onActivated: win.set("jsonInterface", index) }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "TELE"; color: "#3dff6a"; font.bold: true; Layout.preferredWidth: 42 }
                        ValueField { label: "IP"; labelWidth: 20; key: "teleHost"; currentValue: s.teleHost; Layout.fillWidth: true }
                        ValueField { label: "Port"; labelWidth: 30; key: "telePort"; currentValue: s.telePort; Layout.preferredWidth: 120 }
                        ComboBox { property bool arrowKeyEditor: true; model: ["1 Hz", "5 Hz", "10 Hz", "20 Hz"]; currentIndex: s.teleRate; onActivated: win.set("teleRate", index); Layout.preferredWidth: 95 }
                        Button { text: s.teleSending ? "STOP TELE" : "START TELE"; onClicked: win.act("tele") }
                    }
                    ComboBox { property bool arrowKeyEditor: true; Layout.fillWidth: true; model: s.teleInterfaces; currentIndex: s.teleInterface; onActivated: win.set("teleInterface", index) }
                }

                Panel {
                    title: "Data"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 0
                    TabBar {
                        Layout.fillWidth: true
                        currentIndex: detailTab
                        TabButton { text: "FRAME PREVIEW"; onClicked: detailTab = 0 }
                        TabButton { text: "8 MOTOR FEEDBACK"; onClicked: detailTab = 1 }
                        TabButton { text: "MULTICAST RECEIVER"; onClicked: detailTab = 2 }
                    }
                    ScrollView {
                        visible: detailTab === 0
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        TextArea {
                            property bool arrowKeyEditor: true
                            readOnly: true
                            text: s.framePreview
                            color: "#d8e9ec"
                            font.family: "Monospace"
                            font.pixelSize: 12
                            background: Rectangle { color: "#08111e" }
                        }
                    }
                    ColumnLayout {
                        visible: detailTab === 1
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        ScrollView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            Column {
                                spacing: 3
                                Repeater {
                                    model: s.feedback
                                    delegate: Text {
                                        text: modelData.join("  |  ")
                                        color: index % 2 ? "#bed3dc" : "#e5f3f6"
                                        font.family: "Monospace"
                                        font.pixelSize: 11
                                    }
                                }
                            }
                        }
                        Button { text: "SAVE FEEDBACK LOG"; onClicked: win.act("saveFeedback") }
                    }
                    ScrollView {
                        id: receiverScroll
                        visible: detailTab === 2
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 0
                        clip: true
                        contentWidth: receiverContent.width
                        contentHeight: receiverContent.implicitHeight
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                        ScrollBar.vertical.policy: ScrollBar.AsNeeded
                        ColumnLayout {
                        id: receiverContent
                        width: receiverScroll.availableWidth
                        spacing: 8
                        RowLayout {
                            Layout.fillWidth: true
                            ValueField { label: "Multicast IP"; key: "receiveHost"; currentValue: s.receiveHost; Layout.fillWidth: true }
                            ValueField { label: "Port"; key: "receivePort"; currentValue: s.receivePort; Layout.preferredWidth: 140 }
                            Button { text: s.receiving ? "LEAVE" : "JOIN"; onClicked: win.act("receive") }
                        }
                        ComboBox {
                            property bool arrowKeyEditor: true
                            Layout.fillWidth: true
                            model: s.receiveInterfaces
                            currentIndex: s.receiveInterface
                            enabled: !s.receiving
                            onActivated: win.set("receiveInterface", index)
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: s.receiveStatus; color: "#3dff6a"; Layout.fillWidth: true }
                            Button {
                                text: s.saving ? "SAVING" : "SAVE TO FILE"
                                enabled: s.receiving
                                onClicked: win.act("saveTelemetry")
                                background: Rectangle { color: s.saving ? "#1677c7" : "#243c50"; radius: 4 }
                            }
                        }
                        Text { text: s.logStatus; color: "#90a9b8"; wrapMode: Text.Wrap; Layout.fillWidth: true }
                        ComboBox {
                            property bool arrowKeyEditor: true
                            Layout.fillWidth: true
                            model: s.chartSeries
                            currentIndex: s.chartSeriesIndex
                            onActivated: win.set("chartSeriesIndex", index)
                        }
                        Canvas {
                            id: chart
                            Layout.fillWidth: true
                            Layout.preferredHeight: 210
                            onPaint: {
                                var c = getContext("2d")
                                c.reset()
                                c.fillStyle = "#08111e"
                                c.fillRect(0, 0, width, height)
                                c.strokeStyle = "#244056"
                                for (var i = 0; i <= 4; ++i) {
                                    var y = 20 + i * (height - 45) / 4
                                    c.beginPath(); c.moveTo(40, y); c.lineTo(width - 10, y); c.stroke()
                                }
                                var samples = s.chartSamples || []
                                if (samples.length === 0) return
                                var min = samples[0].value, max = min
                                for (var j = 1; j < samples.length; ++j) {
                                    min = Math.min(min, samples[j].value)
                                    max = Math.max(max, samples[j].value)
                                }
                                if (max === min) { min -= 1; max += 1 }
                                var start = s.now - 30000
                                c.strokeStyle = "#3dff6a"
                                c.lineWidth = 2
                                c.beginPath()
                                for (var k = 0; k < samples.length; ++k) {
                                    var x = 40 + (samples[k].time - start) / 30000 * (width - 50)
                                    var py = 20 + (max - samples[k].value) / (max - min) * (height - 45)
                                    if (k === 0) c.moveTo(x, py); else c.lineTo(x, py)
                                }
                                c.stroke()
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: Qt.formatTime(new Date(s.now - 30000), "hh:mm:ss"); color: "#90a9b8" }
                            Item { Layout.fillWidth: true }
                            Text { text: "30 s rolling window"; color: "#90a9b8" }
                            Item { Layout.fillWidth: true }
                            Text { text: Qt.formatTime(new Date(s.now), "hh:mm:ss"); color: "#90a9b8" }
                        }
                        ScrollView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 180
                            clip: true
                            Column {
                                spacing: 2
                                Repeater {
                                    model: s.telemetry
                                    delegate: Text {
                                        text: modelData.join("  |  ")
                                        color: index % 2 ? "#bed3dc" : "#e5f3f6"
                                        font.family: "Monospace"
                                        font.pixelSize: 11
                                    }
                                }
                            }
                        }
                        }
                    }
                }
            }
        }
    }
}
