import QtQuick

// A button that goes down when pressed. "solid" is the one thing to do next.
Item {
    id: btn
    property string text: ""
    property bool solid: false
    property int size: Math.round(height * 0.38)
    property color face: solid ? Ui.sun : Ui.card
    property color edge: Ui.ink
    readonly property int depth: Math.round(height * 0.11)
    readonly property bool down: area.pressed && enabled
    signal clicked()

    implicitWidth: Math.max(height, label.implicitWidth + height * 0.8)
    implicitHeight: 48
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: clicked()
    Keys.onReturnPressed: clicked()
    Keys.onSpacePressed: clicked()

    Rectangle { // where the keyboard is
        visible: btn.activeFocus
        anchors.fill: parent; anchors.margins: -5; radius: top.radius + 5
        color: "transparent"; border.width: 3; border.color: "#8a56f0"
    }
    Rectangle { y: btn.depth; width: parent.width; height: parent.height - btn.depth; radius: top.radius; color: btn.enabled ? btn.edge : "#98a1cc" }
    Rectangle {
        id: top
        y: btn.down ? btn.depth - 1 : 0
        width: parent.width; height: parent.height - btn.depth
        radius: height * 0.34
        color: !btn.enabled ? "#e6eaf8" : area.containsMouse ? Qt.lighter(btn.face, 1.06) : btn.face
        border.width: btn.height >= 56 ? 4 : 3; border.color: btn.enabled ? btn.edge : "#98a1cc"
        Rectangle { // light on the top edge
            visible: btn.solid && btn.enabled
            x: top.radius * 0.7; width: parent.width - x * 2; y: top.border.width; height: Math.max(2, btn.height * 0.06); radius: height / 2
            color: "#ffeca6"
        }
        Text {
            id: label
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.width - 10)
            text: btn.text
            color: btn.enabled ? Ui.ink : "#5b6392"
            font.family: Ui.big; font.pixelSize: btn.size
            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 11
            horizontalAlignment: Text.AlignHCenter
        }
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: btn.clicked()
    }
}
