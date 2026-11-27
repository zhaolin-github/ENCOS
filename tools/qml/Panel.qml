import QtQuick 2.12
import QtQuick.Layouts 1.12

Rectangle {
    id: panel
    property string title: ""
    default property alias content: body.data
    implicitHeight: heading.implicitHeight + body.implicitHeight + 34
    implicitWidth: 320
    color: "#0b1422"
    border.color: "#244056"
    border.width: 1
    radius: 6

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10
        Text {
            id: heading
            text: panel.title.toUpperCase()
            color: "#3dff6a"
            font.pixelSize: 12
            font.bold: true
            font.letterSpacing: 2
            Layout.fillWidth: true
        }
        ColumnLayout {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            spacing: 8
        }
    }
}
