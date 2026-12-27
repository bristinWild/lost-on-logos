import QtQuick

Rectangle {
    id: field
    property alias text: input.text
    property string hint: ""
    signal accepted()
    implicitHeight: 36
    radius: 8
    color: Ui.card
    border.color: input.activeFocus ? Ui.ink : Ui.line

    TextInput {
        id: input
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        color: Ui.ink
        selectByMouse: true
        activeFocusOnTab: true
        font.pixelSize: 14
        Accessible.name: field.hint
        onAccepted: field.accepted()
    }
    Text {
        anchors.fill: input
        verticalAlignment: Text.AlignVCenter
        visible: !input.text
        text: field.hint
        color: Ui.soft
        font.pixelSize: 14
        elide: Text.ElideRight
    }
}
