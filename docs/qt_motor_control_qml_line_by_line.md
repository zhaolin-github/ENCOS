# ENCOS QML UI: line-by-line guide

This guide follows the current QML source in `tools/qml`. It is written for someone new to QML. Each nonblank source line appears below with its original line number and a plain-language explanation. The files themselves remain the source of truth if they change later.

## First, how QML works here

- A QML file describes a tree of visual objects. `{` opens an object or code block; `}` closes it.
- `property` creates a named value. Expressions such as `text: s.status` are **bindings**: QML updates the display when the value changes.
- `id` gives an object a name inside its QML file. `Layout.*` properties are hints to a `RowLayout`, `ColumnLayout`, or `GridLayout` parent.
- `onClicked`, `onActivated`, `onTriggered`, and `onPaint` are event handlers. Their bodies are JavaScript.
- `backend` is a C++ object exposed in `tools/qt_motor_control_qml.cpp`. `backend.qmlState()` reads values, `backend.qmlSetValue(key, value)` changes one value, and `backend.qmlAction(name)` runs a command. The implementation is in `tools/src/ui/qml_bridge.cpp`.
- The 500 ms timer refreshes the state and chart. A button or editor also refreshes state immediately after an action.

**Important:** The QML app creates `MotorControlWindow` as its backend. The QWidget window is not displayed by the QML executable, but its data and command logic are reused.

## Read the files in this order

1. `Panel.qml`: a reusable titled container.
2. `ValueField.qml`: a reusable label and text editor.
3. `main.qml`: the window, layouts, controls, and chart.
4. `motor_dashboard.qrc`: bundles the QML files into the executable.

The tables below follow the actual file order so their line numbers match your editor. A compact line containing several `;` statements performs each statement in order.

## `tools/qml/Panel.qml`

This file defines the `Panel` type used throughout `main.qml`. Its natural height comes from its content.

### Lines 1–36

| Line | Code | What it does |
| ---: | --- | --- |
| 1 | <code>import QtQuick 2.12</code> | Imports the QtQuick module, version 2.12, so its QML types are available. |
| 2 | <code>import QtQuick.Layouts 1.12</code> | Imports the QtQuick.Layouts module, version 1.12, so its QML types are available. |
| 4 | <code>Rectangle {</code> | Creates a colored rectangular visual item. |
| 5 | <code>id: panel</code> | Gives this object a local name so other QML expressions can refer to it. |
| 6 | <code>property string title: ""</code> | Declares a QML property; other expressions can read it and update automatically when it changes. |
| 7 | <code>default property alias content: body.data</code> | Makes children placed inside `Panel { ... }` become children of `body`. |
| 8 | <code>implicitHeight: heading.implicitHeight + body.implicitHeight + 34</code> | Computes a natural panel height from its heading, body, and padding. |
| 9 | <code>implicitWidth: 320</code> | Gives the panel a natural width if the parent does not set one. |
| 10 | <code>color: "#0b1422"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 11 | <code>border.color: "#244056"</code> | Sets this rectangle’s border appearance. |
| 12 | <code>border.width: 1</code> | Sets this rectangle’s border appearance. |
| 13 | <code>radius: 6</code> | Rounds this rectangle’s corners. |
| 15 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 16 | <code>anchors.fill: parent</code> | Makes this item cover its parent. |
| 17 | <code>anchors.margins: 12</code> | Leaves a 12-pixel margin inside the parent. |
| 18 | <code>spacing: 10</code> | Sets the gap between child items. |
| 19 | <code>Text {</code> | Draws a non-editable text label. |
| 20 | <code>id: heading</code> | Gives this object a local name so other QML expressions can refer to it. |
| 21 | <code>text: panel.title.toUpperCase()</code> | Displays the panel’s title in uppercase. |
| 22 | <code>color: "#3dff6a"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 23 | <code>font.pixelSize: 12</code> | Sets the text font, size, weight, or spacing. |
| 24 | <code>font.bold: true</code> | Sets the text font, size, weight, or spacing. |
| 25 | <code>font.letterSpacing: 2</code> | Sets the text font, size, weight, or spacing. |
| 26 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 27 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 28 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 29 | <code>id: body</code> | Gives this object a local name so other QML expressions can refer to it. |
| 30 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 31 | <code>Layout.fillHeight: true</code> | Lets the surrounding layout give this item available vertical space. |
| 32 | <code>Layout.minimumHeight: 0</code> | Allows this area to shrink so its own scrolling can take over. |
| 33 | <code>spacing: 8</code> | Sets the gap between child items. |
| 34 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 35 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 36 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |


## `tools/qml/ValueField.qml`

This file defines one labeled editor. It keeps the displayed text synchronized with C++ while avoiding changes to text the user is typing.

### Lines 1–40

| Line | Code | What it does |
| ---: | --- | --- |
| 1 | <code>import QtQuick 2.12</code> | Imports the QtQuick module, version 2.12, so its QML types are available. |
| 2 | <code>import QtQuick.Layouts 1.12</code> | Imports the QtQuick.Layouts module, version 1.12, so its QML types are available. |
| 3 | <code>import QtQuick.Controls 2.5</code> | Imports the QtQuick.Controls module, version 2.5, so its QML types are available. |
| 5 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 6 | <code>id: row</code> | Gives this object a local name so other QML expressions can refer to it. |
| 7 | <code>property string label: ""</code> | Public label text passed to each reusable value field. |
| 8 | <code>property string key: ""</code> | Backend setting name used when an edited value is submitted. |
| 9 | <code>property var currentValue: ""</code> | Current value supplied by the parent, usually from `s`. |
| 10 | <code>property bool editable: true</code> | Allows the parent to make the text field read-only when needed. |
| 11 | <code>property int labelWidth: 112</code> | Default width of the field’s left label. |
| 12 | <code>function sync() {</code> | Defines how `ValueField` copies a backend value into its text box. |
| 13 | <code>if (!field.activeFocus)</code> | Avoids overwriting text while the user is typing in this field. |
| 14 | <code>field.text = String(row.currentValue === undefined ? "" : row.currentValue)</code> | Copies the backend value into the visible text box as a string. |
| 15 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 16 | <code>spacing: 8</code> | Sets the gap between child items. |
| 17 | <code>Text {</code> | Draws a non-editable text label. |
| 18 | <code>text: row.label</code> | Sets displayed text; if the expression reads a property, QML updates it when that property changes. |
| 19 | <code>color: "#90a9b8"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 20 | <code>font.pixelSize: 12</code> | Sets the text font, size, weight, or spacing. |
| 21 | <code>Layout.preferredWidth: row.labelWidth</code> | Provides a size, position, or stretch hint to the parent layout. |
| 22 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 23 | <code>TextField {</code> | Creates a single-line text editor. |
| 24 | <code>id: field</code> | Gives this object a local name so other QML expressions can refer to it. |
| 25 | <code>property bool arrowKeyEditor: true</code> | Marks this input as an editor so keyboard arrows do not trigger motor movement while it has focus. |
| 26 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 27 | <code>enabled: row.editable</code> | Controls whether the user can interact with this item. |
| 28 | <code>color: "#e5f3f6"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 29 | <code>selectionColor: "#157e86"</code> | Sets the highlight color for selected text. |
| 30 | <code>font.pixelSize: 13</code> | Sets the text font, size, weight, or spacing. |
| 31 | <code>Component.onCompleted: row.sync()</code> | Fills the text box when the QML component is first created. |
| 32 | <code>background: Rectangle {</code> | Defines the visual background of this control. |
| 33 | <code>color: "#101f30"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 34 | <code>border.color: field.activeFocus ? "#3dff6a" : "#315064"</code> | Sets this rectangle’s border appearance. |
| 35 | <code>radius: 3</code> | Rounds this rectangle’s corners. |
| 36 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 37 | <code>onEditingFinished: backend.qmlSetValue(row.key, text)</code> | Sends the edited text to C++ when editing finishes. |
| 38 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 39 | <code>onCurrentValueChanged: sync()</code> | Refreshes visible text whenever the parent supplies a new value. |
| 40 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |


## `tools/qml/main.qml`

The main window has a header, a scrollable left control column, and a right column for JSON controls and three data tabs.

### Lines 1–55

| Line | Code | What it does |
| ---: | --- | --- |
| 1 | <code>import QtQuick 2.12</code> | Imports the QtQuick module, version 2.12, so its QML types are available. |
| 2 | <code>import QtQuick.Controls 2.5</code> | Imports the QtQuick.Controls module, version 2.5, so its QML types are available. |
| 3 | <code>import QtQuick.Controls.Material 2.5</code> | Imports the QtQuick.Controls.Material module, version 2.5, so its QML types are available. |
| 4 | <code>import QtQuick.Layouts 1.12</code> | Imports the QtQuick.Layouts module, version 1.12, so its QML types are available. |
| 5 | <code>import QtQuick.Window 2.12</code> | Imports the QtQuick.Window module, version 2.12, so its QML types are available. |
| 7 | <code>ApplicationWindow {</code> | Creates the top-level application window. |
| 8 | <code>id: win</code> | Gives this object a local name so other QML expressions can refer to it. |
| 9 | <code>visible: true</code> | Controls whether this item is shown. |
| 10 | <code>width: Math.min(Screen.desktopAvailableWidth, 1540)</code> | Sets or limits this item’s size in pixels. |
| 11 | <code>height: Math.min(Screen.desktopAvailableHeight, 900)</code> | Sets or limits this item’s size in pixels. |
| 12 | <code>minimumWidth: 1080</code> | Sets or limits this item’s size in pixels. |
| 13 | <code>minimumHeight: 680</code> | Sets or limits this item’s size in pixels. |
| 14 | <code>title: "ENCOS · Lunar Rover Motor Control"</code> | Sets the title displayed for this window or panel. |
| 15 | <code>color: "#050a12"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 16 | <code>Material.theme: Material.Dark</code> | Uses the dark Material style for Qt Quick Controls in this window. |
| 17 | <code>Material.accent: "#3dff6a"</code> | Uses bright green for Material control highlights. |
| 18 | <code>property var s: backend.qmlState()</code> | Creates the UI state object by asking C++ for the current values. `s` is read throughout this file. |
| 19 | <code>property int detailTab: 0</code> | Stores the selected Data tab: 0 = frame preview, 1 = feedback, 2 = receiver. |
| 20 | <code>property bool matrixOpen: false</code> | Starts the per-motor matrix collapsed; the toggle button changes this value. |
| 22 | <code>Timer {</code> | Creates a repeating callback timer. |
| 23 | <code>interval: 500</code> | Runs the timer every 500 milliseconds. |
| 24 | <code>running: true</code> | Starts the timer as soon as the window exists. |
| 25 | <code>repeat: true</code> | Keeps the timer running after each tick. |
| 26 | <code>onTriggered: {</code> | Runs this callback when the timer fires. |
| 27 | <code>win.s = backend.qmlState()</code> | Reads fresh values from C++ so QML bindings display current data. |
| 28 | <code>chart.requestPaint()</code> | Asks the chart Canvas to redraw with the new telemetry samples. |
| 29 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 30 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 32 | <code>function act(name) {</code> | Defines a helper that runs a named C++ action and refreshes UI state. |
| 33 | <code>backend.qmlAction(name)</code> | Calls the C++ action dispatcher with an action name such as `send` or `up`. |
| 34 | <code>s = backend.qmlState()</code> | Refreshes the state immediately after an action or value change. |
| 35 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 36 | <code>function stepMotor(direction) {</code> | Defines the shared path for mouse and keyboard arrow actions. |
| 37 | <code>act(direction)</code> | Uses the same backend action as the on-screen arrow button. |
| 38 | <code>position8Field.sync()</code> | Refreshes this specific motor field from the latest C++ value. |
| 39 | <code>position2Field.sync()</code> | Refreshes this specific motor field from the latest C++ value. |
| 40 | <code>position6Field.sync()</code> | Refreshes this specific motor field from the latest C++ value. |
| 41 | <code>position4Field.sync()</code> | Refreshes this specific motor field from the latest C++ value. |
| 42 | <code>speed7Field.sync()</code> | Refreshes this specific motor field from the latest C++ value. |
| 43 | <code>speed1Field.sync()</code> | Refreshes this specific motor field from the latest C++ value. |
| 44 | <code>speed5Field.sync()</code> | Refreshes this specific motor field from the latest C++ value. |
| 45 | <code>speed3Field.sync()</code> | Refreshes this specific motor field from the latest C++ value. |
| 46 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 47 | <code>function arrowKeyEditing() {</code> | Checks focus before allowing arrow keys to move motors. |
| 48 | <code>for (var item = win.activeFocusItem; item; item = item.parent) {</code> | Walks from the focused item up through its parents, looking for an editor. |
| 49 | <code>if (item.arrowKeyEditor === true)</code> | Checks whether focus is inside a marked text editor or combo box. |
| 50 | <code>return true</code> | Reports that an editor owns the arrow keys. |
| 51 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 52 | <code>return false</code> | Reports that the keyboard arrows may control motors. |
| 53 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 54 | <code>function set(key, value) {</code> | Defines a helper that writes a value to C++ and refreshes UI state. |
| 55 | <code>backend.qmlSetValue(key, value)</code> | Sends an edited setting to the C++ bridge by its key. |

### Lines 56–110

| Line | Code | What it does |
| ---: | --- | --- |
| 56 | <code>s = backend.qmlState()</code> | Refreshes the state immediately after an action or value change. |
| 57 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 58 | <code>function pillColor(ok) { return ok ? "#174d38" : "#5e292e" }</code> | Returns green for true and red for false; the network badge uses it. |
| 60 | <code>Shortcut { sequence: "Up"; context: Qt.WindowShortcut; autoRepeat: false; enabled: !win.arrowKeyEditing(); onActivated: win.stepMotor("up") }</code> | Handles the Up key: only in this window, no key repeat, disabled while editing, and calls the matching motor step. |
| 61 | <code>Shortcut { sequence: "Down"; context: Qt.WindowShortcut; autoRepeat: false; enabled: !win.arrowKeyEditing(); onActivated: win.stepMotor("down") }</code> | Handles the Down key: only in this window, no key repeat, disabled while editing, and calls the matching motor step. |
| 62 | <code>Shortcut { sequence: "Left"; context: Qt.WindowShortcut; autoRepeat: false; enabled: !win.arrowKeyEditing(); onActivated: win.stepMotor("left") }</code> | Handles the Left key: only in this window, no key repeat, disabled while editing, and calls the matching motor step. |
| 63 | <code>Shortcut { sequence: "Right"; context: Qt.WindowShortcut; autoRepeat: false; enabled: !win.arrowKeyEditing(); onActivated: win.stepMotor("right") }</code> | Handles the Right key: only in this window, no key repeat, disabled while editing, and calls the matching motor step. |
| 65 | <code>Rectangle {</code> | Creates a colored rectangular visual item. |
| 66 | <code>anchors.fill: parent</code> | Makes this item cover its parent. |
| 67 | <code>gradient: Gradient {</code> | Starts a vertical color gradient for the background rectangle. |
| 68 | <code>GradientStop { position: 0; color: "#030609" }</code> | Defines one color position in the gradient. |
| 69 | <code>GradientStop { position: 1; color: "#0a1527" }</code> | Defines one color position in the gradient. |
| 70 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 71 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 72 | <code>Canvas {</code> | Creates an area drawn with JavaScript 2D commands. |
| 73 | <code>anchors.fill: parent</code> | Makes this item cover its parent. |
| 74 | <code>opacity: 0.35</code> | Makes the drawn grid faint so it stays behind the controls. |
| 75 | <code>onPaint: {</code> | Starts the JavaScript drawing callback for this Canvas. |
| 76 | <code>var c = getContext("2d")</code> | Obtains the Canvas 2D drawing context. |
| 77 | <code>c.reset()</code> | Clears old Canvas drawing state before a fresh paint. |
| 78 | <code>c.strokeStyle = "rgba(61,255,106,0.07)"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 79 | <code>for (var x = 0; x &lt; width; x += 40) {</code> | Repeats the following block for each value in the loop. |
| 80 | <code>c.beginPath(); c.moveTo(x, 0); c.lineTo(x, height); c.stroke()</code> | Calls a Canvas 2D drawing function or changes its drawing state. |
| 81 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 82 | <code>for (var y = 0; y &lt; height; y += 40) {</code> | Repeats the following block for each value in the loop. |
| 83 | <code>c.beginPath(); c.moveTo(0, y); c.lineTo(width, y); c.stroke()</code> | Calls a Canvas 2D drawing function or changes its drawing state. |
| 84 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 85 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 86 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 88 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 89 | <code>anchors.fill: parent</code> | Makes this item cover its parent. |
| 90 | <code>anchors.margins: 12</code> | Leaves a 12-pixel margin inside the parent. |
| 91 | <code>spacing: 10</code> | Sets the gap between child items. |
| 92 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 93 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 94 | <code>Text {</code> | Draws a non-editable text label. |
| 95 | <code>text: "ENCOS  /  MOTOR CONTROL"</code> | Sets displayed text; if the expression reads a property, QML updates it when that property changes. |
| 96 | <code>color: "#3dff6a"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 97 | <code>font.pixelSize: 17</code> | Sets the text font, size, weight, or spacing. |
| 98 | <code>font.bold: true</code> | Sets the text font, size, weight, or spacing. |
| 99 | <code>font.letterSpacing: 2</code> | Sets the text font, size, weight, or spacing. |
| 100 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 101 | <code>Item { Layout.fillWidth: true }</code> | Creates an invisible layout or spacer item. |
| 102 | <code>Text { text: s.localIp; color: "#90a9b8"; font.pixelSize: 12 }</code> | Draws a non-editable text label. |
| 103 | <code>Button {</code> | Creates a clickable command button. |
| 104 | <code>text: win.visibility === Window.FullScreen ? "WINDOW" : "FULL SCREEN"</code> | Sets displayed text; if the expression reads a property, QML updates it when that property changes. |
| 105 | <code>onClicked: win.visibility = win.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen</code> | Runs this JavaScript handler after the user clicks or chooses an option. |
| 106 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 107 | <code>Rectangle {</code> | Creates a colored rectangular visual item. |
| 108 | <code>width: 130; height: 25; radius: 4</code> | Sets or limits this item’s size in pixels. |
| 109 | <code>color: pillColor(s.connected)</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 110 | <code>Text { anchors.centerIn: parent; color: "white"; text: s.networkStatus; font.bold: true }</code> | Draws a non-editable text label. |

### Lines 111–165

| Line | Code | What it does |
| ---: | --- | --- |
| 111 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 112 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 114 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 115 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 116 | <code>Layout.fillHeight: true</code> | Lets the surrounding layout give this item available vertical space. |
| 117 | <code>spacing: 10</code> | Sets the gap between child items. |
| 119 | <code>ScrollView {</code> | Makes content scroll when it is larger than the visible area. |
| 120 | <code>id: leftScroll</code> | Gives this object a local name so other QML expressions can refer to it. |
| 121 | <code>Layout.preferredWidth: 500</code> | Suggests a 500-pixel width for the left control column. |
| 122 | <code>Layout.fillHeight: true</code> | Lets the surrounding layout give this item available vertical space. |
| 123 | <code>Layout.minimumWidth: 400</code> | Keeps the left control column at least 400 pixels wide. |
| 124 | <code>clip: true</code> | Hides child content outside this item’s rectangle. |
| 125 | <code>contentWidth: leftContent.width</code> | Sets the left scrollable width from its inner column. |
| 126 | <code>contentHeight: leftContent.implicitHeight</code> | Sets the left scrollable height from its contents. |
| 127 | <code>ScrollBar.horizontal.policy: ScrollBar.AlwaysOff</code> | Disables the horizontal scrollbar. |
| 128 | <code>ScrollBar.vertical.policy: ScrollBar.AlwaysOn</code> | Always shows the left vertical scrollbar. |
| 129 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 130 | <code>id: leftContent</code> | Gives this object a local name so other QML expressions can refer to it. |
| 131 | <code>width: leftScroll.availableWidth</code> | Sizes the inner left column to the visible scroll area. |
| 132 | <code>spacing: 10</code> | Sets the gap between child items. |
| 134 | <code>Panel {</code> | Uses the reusable `Panel.qml` component. |
| 135 | <code>title: "Transport Selection"</code> | Sets the title displayed for this window or panel. |
| 136 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 137 | <code>Layout.preferredHeight: implicitHeight</code> | Uses the component’s content-based height as its preferred height. |
| 138 | <code>TabBar {</code> | Holds a row of selectable tabs. |
| 139 | <code>id: transportTabs</code> | Gives this object a local name so other QML expressions can refer to it. |
| 140 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 141 | <code>currentIndex: s.transport === "SocketCAN" ? 0 : s.transport === "TCP-TCP" ? 1 : 2</code> | Selects the active item by its zero-based index. |
| 142 | <code>TabButton { text: "SOCKETCAN"; onClicked: win.set("transport", "SocketCAN") }</code> | Creates one selectable tab. |
| 143 | <code>TabButton { text: "TCP-TCP"; onClicked: win.set("transport", "TCP-TCP") }</code> | Creates one selectable tab. |
| 144 | <code>TabButton { text: "UDP-CAN"; onClicked: win.set("transport", "UDP-CAN") }</code> | Creates one selectable tab. |
| 145 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 146 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 147 | <code>visible: s.transport === "SocketCAN"</code> | Controls whether this item is shown. |
| 148 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 149 | <code>ValueField { label: "CAN interface"; key: "canInterface"; currentValue: s.canInterface; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 150 | <code>ValueField { label: "CAN bitrate"; key: "canBitrate"; currentValue: s.canBitrate; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 151 | <code>Button { text: "SET BITRATE"; onClicked: win.act("setBitrate") }</code> | Creates a clickable command button. |
| 152 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 153 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 154 | <code>visible: s.transport === "TCP-TCP"</code> | Controls whether this item is shown. |
| 155 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 156 | <code>ValueField { label: "Target IP"; key: "tcpHost"; currentValue: s.tcpHost; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 157 | <code>ValueField { label: "Port"; key: "tcpPort"; currentValue: s.tcpPort; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 158 | <code>ComboBox {</code> | Creates a dropdown choice control. |
| 159 | <code>property bool arrowKeyEditor: true</code> | Marks this input as an editor so keyboard arrows do not trigger motor movement while it has focus. |
| 160 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 161 | <code>model: s.tcpInterfaces</code> | Supplies the list or count of choices or repeated items. |
| 162 | <code>currentIndex: s.tcpInterface</code> | Selects the active item by its zero-based index. |
| 163 | <code>onActivated: win.set("tcpInterface", index)</code> | Runs this JavaScript handler after the user clicks or chooses an option. |
| 164 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 165 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |

### Lines 166–220

| Line | Code | What it does |
| ---: | --- | --- |
| 166 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 167 | <code>visible: s.transport === "UDP-CAN"</code> | Controls whether this item is shown. |
| 168 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 169 | <code>ValueField { label: "Target IP"; key: "udpHost"; currentValue: s.udpHost; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 170 | <code>ValueField { label: "Port"; key: "udpPort"; currentValue: s.udpPort; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 171 | <code>ComboBox {</code> | Creates a dropdown choice control. |
| 172 | <code>property bool arrowKeyEditor: true</code> | Marks this input as an editor so keyboard arrows do not trigger motor movement while it has focus. |
| 173 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 174 | <code>model: s.udpInterfaces</code> | Supplies the list or count of choices or repeated items. |
| 175 | <code>currentIndex: s.udpInterface</code> | Selects the active item by its zero-based index. |
| 176 | <code>onActivated: win.set("udpInterface", index)</code> | Runs this JavaScript handler after the user clicks or chooses an option. |
| 177 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 178 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 179 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 180 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 181 | <code>Text { text: "STATUS"; color: "#90a9b8" }</code> | Draws a non-editable text label. |
| 182 | <code>Text { text: s.status; color: s.connected ? "#3dff6a" : "#ff726d"; font.bold: true }</code> | Draws a non-editable text label. |
| 183 | <code>Item { Layout.fillWidth: true }</code> | Creates an invisible layout or spacer item. |
| 184 | <code>Button { text: s.connected ? "DISCONNECT" : "CONNECT NETWORK"; onClicked: win.act("connect") }</code> | Creates a clickable command button. |
| 185 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 186 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 187 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 188 | <code>ValueField { label: "Send rate (ms)"; key: "sendRate"; currentValue: s.sendRate; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 189 | <code>Button { text: "SET"; onClicked: win.act("setSendRate") }</code> | Creates a clickable command button. |
| 190 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 191 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 193 | <code>Panel {</code> | Uses the reusable `Panel.qml` component. |
| 194 | <code>title: "Motor Commands"</code> | Sets the title displayed for this window or panel. |
| 195 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 196 | <code>Layout.preferredHeight: implicitHeight</code> | Uses the component’s content-based height as its preferred height. |
| 197 | <code>Button {</code> | Creates a clickable command button. |
| 198 | <code>text: (matrixOpen ? "▾  " : "▸  ") + "PER-MOTOR COMMAND MATRIX"</code> | Sets displayed text; if the expression reads a property, QML updates it when that property changes. |
| 199 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 200 | <code>onClicked: matrixOpen = !matrixOpen</code> | Runs this JavaScript handler after the user clicks or chooses an option. |
| 201 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 202 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 203 | <code>visible: matrixOpen</code> | Shows the motor matrix only when its toggle is open. |
| 204 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 205 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 206 | <code>Button { text: "SELECT ALL"; onClicked: win.act("selectAll") }</code> | Creates a clickable command button. |
| 207 | <code>Button { text: "CLEAR ALL"; onClicked: win.act("clearAll") }</code> | Creates a clickable command button. |
| 208 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 209 | <code>Repeater {</code> | Creates a copy of its delegate for each model entry. |
| 210 | <code>model: s.motors</code> | Creates one delegate for each motor returned by the C++ backend. |
| 211 | <code>delegate: ColumnLayout {</code> | Defines the QML object that a Repeater creates for each model entry. |
| 212 | <code>id: motorRow</code> | Gives this object a local name so other QML expressions can refer to it. |
| 213 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 214 | <code>property int motorIndex: index</code> | Keeps the outer motor row index for the nested byte repeater. |
| 215 | <code>property var motor: modelData</code> | Stores the current motor record supplied by the Repeater. |
| 216 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 217 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 218 | <code>CheckBox {</code> | Creates an on/off checkbox. |
| 219 | <code>checked: motor.enabled</code> | Reflects whether this motor is enabled. |
| 220 | <code>onClicked: win.set("motor." + index + ".enabled", checked)</code> | Runs this JavaScript handler after the user clicks or chooses an option. |

### Lines 221–275

| Line | Code | What it does |
| ---: | --- | --- |
| 221 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 222 | <code>Text { text: "M" + motor.id; color: "#e5f3f6"; Layout.preferredWidth: 35 }</code> | Draws a non-editable text label. |
| 223 | <code>ComboBox {</code> | Creates a dropdown choice control. |
| 224 | <code>property bool arrowKeyEditor: true</code> | Marks this input as an editor so keyboard arrows do not trigger motor movement while it has focus. |
| 225 | <code>model: ["spd", "pos", "cur", "tor", "stop", "set-pos", "set-id"]</code> | Supplies the list or count of choices or repeated items. |
| 226 | <code>currentIndex: Math.max(0, model.indexOf(motor.command))</code> | Selects the motor’s command name in the dropdown; defaults to the first item. |
| 227 | <code>onActivated: win.set("motor." + index + ".command", currentText)</code> | Runs this JavaScript handler after the user clicks or chooses an option. |
| 228 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 229 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 230 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 231 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 232 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 233 | <code>Repeater {</code> | Creates a copy of its delegate for each model entry. |
| 234 | <code>model: 8</code> | Creates eight byte editors for one CAN command frame. |
| 235 | <code>delegate: TextField {</code> | Defines the QML object that a Repeater creates for each model entry. |
| 236 | <code>property bool arrowKeyEditor: true</code> | Marks this input as an editor so keyboard arrows do not trigger motor movement while it has focus. |
| 237 | <code>Layout.preferredWidth: 44</code> | Provides a size, position, or stretch hint to the parent layout. |
| 238 | <code>text: motor.bytes[index]</code> | Shows one byte of the current motor command as hexadecimal text. |
| 239 | <code>color: "#e5f3f6"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 240 | <code>font.pixelSize: 11</code> | Sets the text font, size, weight, or spacing. |
| 241 | <code>background: Rectangle { color: "#101f30"; border.color: "#315064" }</code> | Defines the visual background of this control. |
| 242 | <code>onEditingFinished: win.set("motor." + motorRow.motorIndex + ".byte" + index, text)</code> | Runs this callback when the user finishes editing. |
| 243 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 244 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 245 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 246 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 247 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 248 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 249 | <code>Text { text: "POSITION  ·  CAN 8 / 2 / 6 / 4"; color: "#3dff6a"; font.pixelSize: 11 }</code> | Draws a non-editable text label. |
| 250 | <code>GridLayout {</code> | Arranges children by row and column. |
| 251 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 252 | <code>columns: 2</code> | Places children in two grid columns. |
| 253 | <code>ValueField { id: position8Field; label: "CAN 8 POS"; key: "position8"; currentValue: s.position8; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 254 | <code>ValueField { id: position2Field; label: "CAN 2 POS"; key: "position2"; currentValue: s.position2; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 255 | <code>ValueField { id: position6Field; label: "CAN 6 POS"; key: "position6"; currentValue: s.position6; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 256 | <code>ValueField { id: position4Field; label: "CAN 4 POS"; key: "position4"; currentValue: s.position4; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 257 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 258 | <code>ValueField { label: "POS speed rpm"; key: "positionSpeed"; currentValue: s.positionSpeed; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 259 | <code>ValueField { label: "POS current A"; key: "positionCurrent"; currentValue: s.positionCurrent; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 260 | <code>Button { text: "SET DIRECTION"; onClicked: win.act("setDirection") }</code> | Creates a clickable command button. |
| 261 | <code>Text { text: "SPEED  ·  CAN 7 / 1 / 5 / 3"; color: "#3dff6a"; font.pixelSize: 11 }</code> | Draws a non-editable text label. |
| 262 | <code>GridLayout {</code> | Arranges children by row and column. |
| 263 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 264 | <code>columns: 2</code> | Places children in two grid columns. |
| 265 | <code>ValueField { id: speed7Field; label: "CAN 7 speed"; key: "speed7"; currentValue: s.speed7; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 266 | <code>ValueField { id: speed1Field; label: "CAN 1 speed"; key: "speed1"; currentValue: s.speed1; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 267 | <code>ValueField { id: speed5Field; label: "CAN 5 speed"; key: "speed5"; currentValue: s.speed5; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 268 | <code>ValueField { id: speed3Field; label: "CAN 3 speed"; key: "speed3"; currentValue: s.speed3; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 269 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 270 | <code>ValueField { label: "Speed current A"; key: "speedCurrent"; currentValue: s.speedCurrent; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 271 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 272 | <code>Button { text: "SET SPEED"; onClicked: win.act("setSpeed") }</code> | Creates a clickable command button. |
| 273 | <code>Button { text: s.calibrating ? "READING..." : "CALIBRATION"; enabled: !s.calibrating; onClicked: win.act("calibrate") }</code> | Creates a clickable command button. |
| 274 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 275 | <code>GridLayout {</code> | Arranges children by row and column. |

### Lines 276–330

| Line | Code | What it does |
| ---: | --- | --- |
| 276 | <code>Layout.alignment: Qt.AlignHCenter</code> | Centers this item horizontally within its layout. |
| 277 | <code>columns: 3</code> | Creates three columns for the cross-shaped arrow pad. |
| 278 | <code>rowSpacing: 2</code> | Leaves two pixels between grid rows. |
| 279 | <code>columnSpacing: 2</code> | Leaves two pixels between grid columns. |
| 280 | <code>Button { text: "▲"; Layout.row: 0; Layout.column: 1; Layout.preferredWidth: 42; onClicked: win.stepMotor("up") }</code> | Creates a clickable command button. |
| 281 | <code>Button { text: "◀"; Layout.row: 1; Layout.column: 0; Layout.preferredWidth: 42; onClicked: win.stepMotor("left") }</code> | Creates a clickable command button. |
| 282 | <code>Button { text: "▶"; Layout.row: 1; Layout.column: 2; Layout.preferredWidth: 42; onClicked: win.stepMotor("right") }</code> | Creates a clickable command button. |
| 283 | <code>Button { text: "▼"; Layout.row: 2; Layout.column: 1; Layout.preferredWidth: 42; onClicked: win.stepMotor("down") }</code> | Creates a clickable command button. |
| 284 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 285 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 286 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 287 | <code>Button { text: "SEND ENABLED MOTORS"; onClicked: win.act("send") }</code> | Creates a clickable command button. |
| 288 | <code>Button { text: "STOP SENDING"; onClicked: win.act("stopSending") }</code> | Creates a clickable command button. |
| 289 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 290 | <code>Button {</code> | Creates a clickable command button. |
| 291 | <code>text: "EMERGENCY STOP"</code> | Sets displayed text; if the expression reads a property, QML updates it when that property changes. |
| 292 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 293 | <code>onClicked: win.act("emergencyStop")</code> | Runs this JavaScript handler after the user clicks or chooses an option. |
| 294 | <code>background: Rectangle { color: "#a52b30"; radius: 4 }</code> | Defines the visual background of this control. |
| 295 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 296 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 297 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 298 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 300 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 301 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 302 | <code>Layout.fillHeight: true</code> | Lets the surrounding layout give this item available vertical space. |
| 303 | <code>spacing: 10</code> | Sets the gap between child items. |
| 304 | <code>Panel {</code> | Uses the reusable `Panel.qml` component. |
| 305 | <code>title: "JSON Multicast"</code> | Sets the title displayed for this window or panel. |
| 306 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 307 | <code>Layout.preferredHeight: implicitHeight</code> | Uses the component’s content-based height as its preferred height. |
| 308 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 309 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 310 | <code>Text { text: "CMD"; color: "#3dff6a"; font.bold: true; Layout.preferredWidth: 42 }</code> | Draws a non-editable text label. |
| 311 | <code>ValueField { label: "IP"; labelWidth: 20; key: "jsonHost"; currentValue: s.jsonHost; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 312 | <code>ValueField { label: "Port"; labelWidth: 30; key: "jsonPort"; currentValue: s.jsonPort; Layout.preferredWidth: 120 }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 313 | <code>ComboBox { property bool arrowKeyEditor: true; model: ["1 Hz", "5 Hz", "10 Hz", "20 Hz"]; currentIndex: s.jsonRate; onActivated: win.set("jsonRate", index); Layout.preferredWidth: 95 }</code> | Creates a dropdown choice control. |
| 314 | <code>Button { text: s.jsonSending ? "STOP CMD" : "START CMD"; onClicked: win.act("json") }</code> | Creates a clickable command button. |
| 315 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 316 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 317 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 318 | <code>ValueField { label: "Duration s"; labelWidth: 80; key: "jsonDuration"; currentValue: s.jsonDuration; Layout.preferredWidth: 200 }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 319 | <code>ComboBox { property bool arrowKeyEditor: true; Layout.fillWidth: true; model: s.jsonInterfaces; currentIndex: s.jsonInterface; onActivated: win.set("jsonInterface", index) }</code> | Creates a dropdown choice control. |
| 320 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 321 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 322 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 323 | <code>Text { text: "TELE"; color: "#3dff6a"; font.bold: true; Layout.preferredWidth: 42 }</code> | Draws a non-editable text label. |
| 324 | <code>ValueField { label: "IP"; labelWidth: 20; key: "teleHost"; currentValue: s.teleHost; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 325 | <code>ValueField { label: "Port"; labelWidth: 30; key: "telePort"; currentValue: s.telePort; Layout.preferredWidth: 120 }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 326 | <code>ComboBox { property bool arrowKeyEditor: true; model: ["1 Hz", "5 Hz", "10 Hz", "20 Hz"]; currentIndex: s.teleRate; onActivated: win.set("teleRate", index); Layout.preferredWidth: 95 }</code> | Creates a dropdown choice control. |
| 327 | <code>Button { text: s.teleSending ? "STOP TELE" : "START TELE"; onClicked: win.act("tele") }</code> | Creates a clickable command button. |
| 328 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 329 | <code>ComboBox { property bool arrowKeyEditor: true; Layout.fillWidth: true; model: s.teleInterfaces; currentIndex: s.teleInterface; onActivated: win.set("teleInterface", index) }</code> | Creates a dropdown choice control. |
| 330 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |

### Lines 331–385

| Line | Code | What it does |
| ---: | --- | --- |
| 332 | <code>Panel {</code> | Uses the reusable `Panel.qml` component. |
| 333 | <code>title: "Data"</code> | Sets the title displayed for this window or panel. |
| 334 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 335 | <code>Layout.fillHeight: true</code> | Lets the surrounding layout give this item available vertical space. |
| 336 | <code>Layout.minimumHeight: 0</code> | Allows this area to shrink so its own scrolling can take over. |
| 337 | <code>TabBar {</code> | Holds a row of selectable tabs. |
| 338 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 339 | <code>currentIndex: detailTab</code> | Highlights the tab named by `detailTab`. |
| 340 | <code>TabButton { text: "FRAME PREVIEW"; onClicked: detailTab = 0 }</code> | Creates one selectable tab. |
| 341 | <code>TabButton { text: "8 MOTOR FEEDBACK"; onClicked: detailTab = 1 }</code> | Creates one selectable tab. |
| 342 | <code>TabButton { text: "MULTICAST RECEIVER"; onClicked: detailTab = 2 }</code> | Creates one selectable tab. |
| 343 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 344 | <code>ScrollView {</code> | Makes content scroll when it is larger than the visible area. |
| 345 | <code>visible: detailTab === 0</code> | Shows only the Frame Preview page when tab 0 is selected. |
| 346 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 347 | <code>Layout.fillHeight: true</code> | Lets the surrounding layout give this item available vertical space. |
| 348 | <code>TextArea {</code> | Creates a multi-line text display or editor. |
| 349 | <code>property bool arrowKeyEditor: true</code> | Marks this input as an editor so keyboard arrows do not trigger motor movement while it has focus. |
| 350 | <code>readOnly: true</code> | Prevents editing the preview text. |
| 351 | <code>text: s.framePreview</code> | Shows the frame preview generated by C++. |
| 352 | <code>color: "#d8e9ec"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 353 | <code>font.family: "Monospace"</code> | Uses a fixed-width font so columns and frame data line up. |
| 354 | <code>font.pixelSize: 12</code> | Sets the text font, size, weight, or spacing. |
| 355 | <code>background: Rectangle { color: "#08111e" }</code> | Defines the visual background of this control. |
| 356 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 357 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 358 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 359 | <code>visible: detailTab === 1</code> | Shows only the Motor Feedback page when tab 1 is selected. |
| 360 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 361 | <code>Layout.fillHeight: true</code> | Lets the surrounding layout give this item available vertical space. |
| 362 | <code>ScrollView {</code> | Makes content scroll when it is larger than the visible area. |
| 363 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 364 | <code>Layout.fillHeight: true</code> | Lets the surrounding layout give this item available vertical space. |
| 365 | <code>clip: true</code> | Hides child content outside this item’s rectangle. |
| 366 | <code>Column {</code> | Stacks children vertically without `Layout.*` behavior. |
| 367 | <code>spacing: 3</code> | Sets the gap between child items. |
| 368 | <code>Repeater {</code> | Creates a copy of its delegate for each model entry. |
| 369 | <code>model: s.feedback</code> | Creates one display row for each motor feedback row. |
| 370 | <code>delegate: Text {</code> | Defines the QML object that a Repeater creates for each model entry. |
| 371 | <code>text: modelData.join("  &#124;  ")</code> | Joins the cells in the current row into one readable line. |
| 372 | <code>color: index % 2 ? "#bed3dc" : "#e5f3f6"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 373 | <code>font.family: "Monospace"</code> | Uses a fixed-width font so columns and frame data line up. |
| 374 | <code>font.pixelSize: 11</code> | Sets the text font, size, weight, or spacing. |
| 375 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 376 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 377 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 378 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 379 | <code>Button { text: "SAVE FEEDBACK LOG"; onClicked: win.act("saveFeedback") }</code> | Creates a clickable command button. |
| 380 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 381 | <code>ScrollView {</code> | Makes content scroll when it is larger than the visible area. |
| 382 | <code>id: receiverScroll</code> | Gives this object a local name so other QML expressions can refer to it. |
| 383 | <code>visible: detailTab === 2</code> | Shows only the Multicast Receiver page when tab 2 is selected. |
| 384 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 385 | <code>Layout.fillHeight: true</code> | Lets the surrounding layout give this item available vertical space. |

### Lines 386–440

| Line | Code | What it does |
| ---: | --- | --- |
| 386 | <code>Layout.minimumHeight: 0</code> | Allows this area to shrink so its own scrolling can take over. |
| 387 | <code>clip: true</code> | Hides child content outside this item’s rectangle. |
| 388 | <code>contentWidth: receiverContent.width</code> | Makes the receiver scroll area as wide as its content. |
| 389 | <code>contentHeight: receiverContent.implicitHeight</code> | Sets receiver scroll height from its contents. |
| 390 | <code>ScrollBar.horizontal.policy: ScrollBar.AlwaysOff</code> | Disables the horizontal scrollbar. |
| 391 | <code>ScrollBar.vertical.policy: ScrollBar.AsNeeded</code> | Shows a vertical scrollbar only when content is taller than the view. |
| 392 | <code>ColumnLayout {</code> | Arranges children vertically and respects `Layout.*` sizing. |
| 393 | <code>id: receiverContent</code> | Gives this object a local name so other QML expressions can refer to it. |
| 394 | <code>width: receiverScroll.availableWidth</code> | Sizes the receiver column to the visible scroll area. |
| 395 | <code>spacing: 8</code> | Sets the gap between child items. |
| 396 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 397 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 398 | <code>ValueField { label: "Multicast IP"; key: "receiveHost"; currentValue: s.receiveHost; Layout.fillWidth: true }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 399 | <code>ValueField { label: "Port"; key: "receivePort"; currentValue: s.receivePort; Layout.preferredWidth: 140 }</code> | Uses the reusable `ValueField.qml` label and editor component. |
| 400 | <code>Button { text: s.receiving ? "LEAVE" : "JOIN"; onClicked: win.act("receive") }</code> | Creates a clickable command button. |
| 401 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 402 | <code>ComboBox {</code> | Creates a dropdown choice control. |
| 403 | <code>property bool arrowKeyEditor: true</code> | Marks this input as an editor so keyboard arrows do not trigger motor movement while it has focus. |
| 404 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 405 | <code>model: s.receiveInterfaces</code> | Supplies the list or count of choices or repeated items. |
| 406 | <code>currentIndex: s.receiveInterface</code> | Selects the active item by its zero-based index. |
| 407 | <code>enabled: !s.receiving</code> | Locks the interface choice while joined to the multicast group. |
| 408 | <code>onActivated: win.set("receiveInterface", index)</code> | Runs this JavaScript handler after the user clicks or chooses an option. |
| 409 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 410 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 411 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 412 | <code>Text { text: s.receiveStatus; color: "#3dff6a"; Layout.fillWidth: true }</code> | Draws a non-editable text label. |
| 413 | <code>Button {</code> | Creates a clickable command button. |
| 414 | <code>text: s.saving ? "SAVING" : "SAVE TO FILE"</code> | Sets displayed text; if the expression reads a property, QML updates it when that property changes. |
| 415 | <code>enabled: s.receiving</code> | Allows saving only after the receiver has joined. |
| 416 | <code>onClicked: win.act("saveTelemetry")</code> | Runs this JavaScript handler after the user clicks or chooses an option. |
| 417 | <code>background: Rectangle { color: s.saving ? "#1677c7" : "#243c50"; radius: 4 }</code> | Defines the visual background of this control. |
| 418 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 419 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 420 | <code>Text { text: s.logStatus; color: "#90a9b8"; wrapMode: Text.Wrap; Layout.fillWidth: true }</code> | Draws a non-editable text label. |
| 421 | <code>ComboBox {</code> | Creates a dropdown choice control. |
| 422 | <code>property bool arrowKeyEditor: true</code> | Marks this input as an editor so keyboard arrows do not trigger motor movement while it has focus. |
| 423 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 424 | <code>model: s.chartSeries</code> | Supplies the list or count of choices or repeated items. |
| 425 | <code>currentIndex: s.chartSeriesIndex</code> | Selects the active item by its zero-based index. |
| 426 | <code>onActivated: win.set("chartSeriesIndex", index)</code> | Runs this JavaScript handler after the user clicks or chooses an option. |
| 427 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 428 | <code>Canvas {</code> | Creates an area drawn with JavaScript 2D commands. |
| 429 | <code>id: chart</code> | Gives this object a local name so other QML expressions can refer to it. |
| 430 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 431 | <code>Layout.preferredHeight: 210</code> | Provides a size, position, or stretch hint to the parent layout. |
| 432 | <code>onPaint: {</code> | Starts the JavaScript drawing callback for this Canvas. |
| 433 | <code>var c = getContext("2d")</code> | Obtains the Canvas 2D drawing context. |
| 434 | <code>c.reset()</code> | Clears old Canvas drawing state before a fresh paint. |
| 435 | <code>c.fillStyle = "#08111e"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 436 | <code>c.fillRect(0, 0, width, height)</code> | Fills the complete Canvas background. |
| 437 | <code>c.strokeStyle = "#244056"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 438 | <code>for (var i = 0; i &lt;= 4; ++i) {</code> | Repeats the following block for each value in the loop. |
| 439 | <code>var y = 20 + i * (height - 45) / 4</code> | Creates a JavaScript local variable for this calculation. |
| 440 | <code>c.beginPath(); c.moveTo(40, y); c.lineTo(width - 10, y); c.stroke()</code> | Calls a Canvas 2D drawing function or changes its drawing state. |

### Lines 441–493

| Line | Code | What it does |
| ---: | --- | --- |
| 441 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 442 | <code>var samples = s.chartSamples &#124;&#124; []</code> | Uses backend chart samples, or an empty list if none are available. |
| 443 | <code>if (samples.length === 0) return</code> | Stops drawing the curve when no telemetry samples exist. |
| 444 | <code>var min = samples[0].value, max = min</code> | Starts the vertical value range from the first sample. |
| 445 | <code>for (var j = 1; j &lt; samples.length; ++j) {</code> | Repeats the following block for each value in the loop. |
| 446 | <code>min = Math.min(min, samples[j].value)</code> | Updates the smallest value seen in the sample list. |
| 447 | <code>max = Math.max(max, samples[j].value)</code> | Updates the largest value seen in the sample list. |
| 448 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 449 | <code>if (max === min) { min -= 1; max += 1 }</code> | Expands a flat range so the graph has a usable vertical scale. |
| 450 | <code>var start = s.now - 30000</code> | Sets the left edge of the rolling chart to 30 seconds ago. |
| 451 | <code>c.strokeStyle = "#3dff6a"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 452 | <code>c.lineWidth = 2</code> | Draws the telemetry curve with a two-pixel stroke. |
| 453 | <code>c.beginPath()</code> | Starts a new Canvas path. |
| 454 | <code>for (var k = 0; k &lt; samples.length; ++k) {</code> | Repeats the following block for each value in the loop. |
| 455 | <code>var x = 40 + (samples[k].time - start) / 30000 * (width - 50)</code> | Maps a sample timestamp into the 30-second horizontal chart area. |
| 456 | <code>var py = 20 + (max - samples[k].value) / (max - min) * (height - 45)</code> | Maps a sample value into the vertical chart area. |
| 457 | <code>if (k === 0) c.moveTo(x, py); else c.lineTo(x, py)</code> | Starts the curve at the first point, then connects each later point. |
| 458 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 459 | <code>c.stroke()</code> | Draws the current path outline. |
| 460 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 461 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 462 | <code>RowLayout {</code> | Arranges children horizontally and respects `Layout.*` sizing. |
| 463 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 464 | <code>Text { text: Qt.formatTime(new Date(s.now - 30000), "hh:mm:ss"); color: "#90a9b8" }</code> | Draws a non-editable text label. |
| 465 | <code>Item { Layout.fillWidth: true }</code> | Creates an invisible layout or spacer item. |
| 466 | <code>Text { text: "30 s rolling window"; color: "#90a9b8" }</code> | Draws a non-editable text label. |
| 467 | <code>Item { Layout.fillWidth: true }</code> | Creates an invisible layout or spacer item. |
| 468 | <code>Text { text: Qt.formatTime(new Date(s.now), "hh:mm:ss"); color: "#90a9b8" }</code> | Draws a non-editable text label. |
| 469 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 470 | <code>ScrollView {</code> | Makes content scroll when it is larger than the visible area. |
| 471 | <code>Layout.fillWidth: true</code> | Lets the surrounding layout give this item available horizontal space. |
| 472 | <code>Layout.preferredHeight: 180</code> | Provides a size, position, or stretch hint to the parent layout. |
| 473 | <code>clip: true</code> | Hides child content outside this item’s rectangle. |
| 474 | <code>Column {</code> | Stacks children vertically without `Layout.*` behavior. |
| 475 | <code>spacing: 2</code> | Sets the gap between child items. |
| 476 | <code>Repeater {</code> | Creates a copy of its delegate for each model entry. |
| 477 | <code>model: s.telemetry</code> | Creates one display row for each received telemetry entry. |
| 478 | <code>delegate: Text {</code> | Defines the QML object that a Repeater creates for each model entry. |
| 479 | <code>text: modelData.join("  &#124;  ")</code> | Joins the cells in the current row into one readable line. |
| 480 | <code>color: index % 2 ? "#bed3dc" : "#e5f3f6"</code> | Sets the color used for this UI item or Canvas drawing operation. |
| 481 | <code>font.family: "Monospace"</code> | Uses a fixed-width font so columns and frame data line up. |
| 482 | <code>font.pixelSize: 11</code> | Sets the text font, size, weight, or spacing. |
| 483 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 484 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 485 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 486 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 487 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 488 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 489 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 490 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 491 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 492 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |
| 493 | <code>}</code> | Closes the current QML object, function, or JavaScript block. |


## `tools/qml/motor_dashboard.qrc`

Qt compiles this resource file into the application, so `main.qml` loads from `qrc:/qml/main.qml`.

### Lines 1–7

| Line | Code | What it does |
| ---: | --- | --- |
| 1 | <code>&lt;RCC&gt;</code> | Begins a Qt resource collection. |
| 2 | <code>&lt;qresource prefix="/qml"&gt;</code> | Places these files under the `qrc:/qml/` resource path. |
| 3 | <code>&lt;file&gt;main.qml&lt;/file&gt;</code> | Bundles the main window QML into the executable. |
| 4 | <code>&lt;file&gt;Panel.qml&lt;/file&gt;</code> | Bundles the reusable panel component. |
| 5 | <code>&lt;file&gt;ValueField.qml&lt;/file&gt;</code> | Bundles the reusable label and input component. |
| 6 | <code>&lt;/qresource&gt;</code> | Ends the resource folder. |
| 7 | <code>&lt;/RCC&gt;</code> | Ends the resource collection. |

## Trace one user action

1. In `main.qml`, clicking the Up button calls `win.stepMotor("up")`. The Up keyboard shortcut calls the same function when an editor does not have focus.
2. `stepMotor()` calls `act("up")` and synchronizes the visible position and speed fields.
3. `act()` calls `backend.qmlAction("up")` in C++ and rereads `backend.qmlState()`.
4. The C++ bridge calls `MotorControlWindow::onArrowUpClicked()`. That handler changes the speed values for CAN 7, 5, 1, and 3 and prepares their command bytes.
5. QML bindings that read `s.speed7`, `s.speed5`, `s.speed1`, and `s.speed3` then display the new values.

## Try a small change

To learn safely, change the heading text in `main.qml`, rebuild `qt_motor_control_qml`, and run it. Then change a `spacing` value and observe how the layout moves. Observe how QML bindings update the displayed controls.

```bash
cmake --build build --target qt_motor_control_qml -j4
./build/qt_motor_control_qml
```
