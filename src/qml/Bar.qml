import QtQuick

// How much of something: a score, or part of a download.
Rectangle {
    id: bar
    property real value: 0
    property color fill: Ui.good
    readonly property int line: height >= 24 ? 4 : 3
    implicitHeight: 30
    radius: height / 2; color: Ui.paper; border.width: line; border.color: Ui.ink
    Rectangle {
        visible: bar.value > 0
        x: bar.line; y: bar.line; height: parent.height - bar.line * 2; radius: height / 2
        width: Math.max(height, (bar.width - bar.line * 2) * Math.max(0, Math.min(1, bar.value)))
        color: bar.fill
        Behavior on width { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
        Rectangle { visible: parent.width > parent.height * 2; x: parent.radius * 0.6; y: 1; width: parent.width - x * 2; height: parent.height * 0.28; radius: height / 2; color: "#ffffff"; opacity: 0.45 }
    }
}
