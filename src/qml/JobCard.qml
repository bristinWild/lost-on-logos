import QtQuick

// The download under way: Pip walks the road from the click to the last photo.
Plate {
    id: card
    property var store: null
    readonly property bool active: store.job.active === true
    readonly property real done: Math.max(0, Math.min(1, store.job.progress || 0))
    objectName: "job"
    visible: active || !!store.job.error
    height: (active ? words.height + 132 : Math.max(110, words.height + 36)) + depth
    radius: 28; depth: 10

    Image {
        visible: !card.active
        x: 18; anchors.verticalCenter: parent.verticalCenter; width: 92; height: 92
        source: "art/pip-lost.png"; smooth: true; mipmap: true
    }
    Column {
        id: words
        x: card.active ? 26 : 122; y: card.active ? 18 : (card.room - height) / 2
        width: parent.width - x - button.width - 40
        spacing: 3
        Title {
            width: parent.width; elide: Text.ElideRight; font.pixelSize: 25
            text: (card.store.job.name || "") + (card.active ? " is on its way" : "")
        }
        Label {
            width: parent.width
            text: card.store.job.error || (card.store.job.parts > 1 ? "Step " + card.store.job.part + " of " + card.store.job.parts + ": " : "")
                  + (card.store.job.step || "") + (card.store.job.detail ? " \u00b7 " + card.store.job.detail : "")
        }
    }
    Btn {
        id: button
        anchors.right: parent.right; anchors.rightMargin: 22
        y: card.active ? 20 : (card.room - height) / 2
        text: card.active ? "Cancel" : "Dismiss"
        onClicked: card.active ? card.store.call(card.store.backend.cancelJob()) : card.store.job = ({})
    }
    Rectangle {
        id: road
        visible: card.active
        x: 24; width: parent.width - 48 - percent.width - 12; height: 34; y: card.room - height - 20
        radius: height / 2; color: Ui.line; border.width: 4; border.color: Ui.ink
        Item {
            x: 4; y: 4; height: parent.height - 8; clip: true
            width: Math.max(26, (road.width - 8) * card.done)
            Behavior on width { NumberAnimation { duration: 300 } }
            Rectangle { width: Math.max(parent.width, height); height: parent.height; radius: height / 2; color: Ui.road }
            Row {
                x: 12; anchors.verticalCenter: parent.verticalCenter; spacing: 10
                Repeater { model: Math.ceil(road.width / 26); Rectangle { width: 16; height: 4; radius: 2; color: "#ffe27a" } }
            }
        }
        Image {
            id: pip
            width: 80; height: 80; y: 18 - 73
            x: 4 + Math.max(26, (road.width - 8) * card.done) - 40
            Behavior on x { NumberAnimation { duration: 300 } }
            source: "art/pip-walk.png"; smooth: true; mipmap: true
            transformOrigin: Item.Bottom
            SequentialAnimation on rotation { // something moves even while nothing arrives
                running: card.active; loops: Animation.Infinite
                NumberAnimation { from: -5; to: 5; duration: 340; easing.type: Easing.InOutSine }
                NumberAnimation { from: 5; to: -5; duration: 340; easing.type: Easing.InOutSine }
            }
        }
    }
    Title {
        id: percent
        objectName: "percent"
        visible: card.active
        anchors.right: parent.right; anchors.rightMargin: 24; anchors.verticalCenter: road.verticalCenter
        width: 56; horizontalAlignment: Text.AlignRight
        text: Math.floor(card.done * 100) + "%"; font.pixelSize: 24
    }
}
