import QtQuick

// A button: "solid" is the one thing to do next, the rest are quiet.
Rectangle {
    id: btn
    property string text: ""
    property bool solid: false
    property bool busy: false
    signal clicked()

    implicitWidth: Math.max(height, label.implicitWidth + 28)
    implicitHeight: 36
    radius: 8
    color: solid ? (area.containsMouse && enabled ? Ui.accentDark : Ui.accent) : (area.containsMouse && enabled ? "#efece3" : Ui.card)
    border.width: solid ? 0 : 1
    border.color: activeFocus ? Ui.ink : Ui.line
    opacity: enabled ? 1 : 0.45
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: text
    Keys.onReturnPressed: clicked()
    Keys.onSpacePressed: clicked()

    Text {
        id: label
        anchors.centerIn: parent
        text: btn.text
        color: btn.solid ? "#ffffff" : Ui.ink
        font.pixelSize: 14
        font.weight: btn.solid ? Font.DemiBold : Font.Medium
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: btn.clicked()
    }
}
