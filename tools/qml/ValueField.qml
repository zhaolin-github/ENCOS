import QtQuick 2.12
import QtQuick.Layouts 1.12
import QtQuick.Controls 2.5

RowLayout {
    id: row
    property string label: ""
    property string key: ""
    property var currentValue: ""
    property bool editable: true
    property int labelWidth: 112
    function sync() {
        if (!field.activeFocus)
            field.text = String(row.currentValue === undefined ? "" : row.currentValue)
    }
    spacing: 8
    Text {
        text: row.label
        color: "#90a9b8"
        font.pixelSize: 12
        Layout.preferredWidth: row.labelWidth
    }
    TextField {
        id: field
        property bool arrowKeyEditor: true
        Layout.fillWidth: true
        enabled: row.editable
        color: "#e5f3f6"
        selectionColor: "#157e86"
        font.pixelSize: 13
        Component.onCompleted: row.sync()
        background: Rectangle {
            color: "#101f30"
            border.color: field.activeFocus ? "#3dff6a" : "#315064"
            radius: 3
        }
        onEditingFinished: backend.qmlSetValue(row.key, text)
    }
    onCurrentValueChanged: sync()
}
