import QtQuick

// A thick tile to put things on. Its height includes the part below the edge.
Item {
    id: plate
    default property alias inside: face.data
    property int depth: 8
    property int line: 4
    property real radius: 26
    property color color: Ui.card
    property color edge: Ui.ink
    readonly property real room: height - depth
    Rectangle { y: plate.depth; width: parent.width; height: plate.room; radius: plate.radius; color: plate.edge }
    Rectangle { id: face; width: parent.width; height: plate.room; radius: plate.radius; color: plate.color; border.width: plate.line; border.color: plate.edge }
}
