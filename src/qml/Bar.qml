import QtQuick

// A progress bar that shows life while it waits: a light runs along it.
Rectangle {
    id: bar
    property real value: 0
    radius: height / 2; color: Ui.line; clip: true
    Rectangle {
        height: parent.height; radius: height / 2; color: Ui.accent
        width: Math.max(height, bar.width * Math.max(0, Math.min(1, bar.value)))
        Behavior on width { NumberAnimation { duration: 300 } }
    }
    Rectangle {
        id: light
        width: bar.width * 0.18; height: parent.height; radius: height / 2
        color: "#ffffff"; opacity: 0.55
        NumberAnimation on x { running: bar.visible; from: -light.width; to: bar.width; duration: 1500; loops: Animation.Infinite }
    }
}
