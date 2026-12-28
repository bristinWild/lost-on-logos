import QtQuick

Rectangle {
    id: field
    property alias text: input.text
    property string hint: ""
    signal accepted()
    implicitHeight: 50
    radius: 17
    color: Ui.card
    border.width: 3
    border.color: input.activeFocus ? "#8a56f0" : Ui.ink

    TextInput {
        id: input
        anchors.fill: parent
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        color: Ui.ink
        selectByMouse: true
        activeFocusOnTab: true
        font.family: Ui.body; font.pixelSize: 16; font.weight: Font.Bold
        Accessible.name: field.hint
        onAccepted: field.accepted()
    }
    Text {
        anchors.fill: input
        verticalAlignment: Text.AlignVCenter
        visible: !input.text
        text: field.hint
        color: Ui.road
        font: input.font
        elide: Text.ElideRight
    }
}
