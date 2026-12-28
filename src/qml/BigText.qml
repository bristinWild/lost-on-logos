import QtQuick

// A name or a score as a solid thing: yellow, outlined, standing up.
Item {
    id: big
    property string text: ""
    property int size: 80
    property color color: Ui.sun
    readonly property real edge: Math.max(3, size * 0.075)
    readonly property real depth: size * 0.09
    implicitWidth: face.implicitWidth + edge * 2
    implicitHeight: face.implicitHeight + edge * 2 + depth
    Accessible.role: Accessible.StaticText
    Accessible.name: text

    component Copy: Text { text: big.text; font.family: Ui.big; font.pixelSize: big.size; lineHeight: 0.86; color: Ui.ink }
    Repeater {
        model: 32 // the outline: round the letter, then round its foot
        Copy {
            required property int index
            readonly property real a: index % 16 * Math.PI / 8
            x: big.edge + Math.cos(a) * big.edge
            y: big.edge + Math.sin(a) * big.edge + (index < 16 ? 0 : big.depth)
        }
    }
    Copy { id: face; x: big.edge; y: big.edge; color: big.color }
}
