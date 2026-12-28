import QtQuick

// The download under way: which part it is at, and one bar for all of it.
Rectangle {
    id: card
    property var store: null
    readonly property bool active: store.job.active === true
    objectName: "job"
    visible: active || !!store.job.error
    height: box.implicitHeight + 28
    radius: Ui.radius; color: Ui.card; border.color: "#cfc9ba"

    Column {
        id: box
        x: 18; y: 14; width: parent.width - 36 - button.width - 14
        spacing: 7
        Item {
            width: parent.width; height: name.height
            Text { id: name; width: parent.width - percent.width - 10; elide: Text.ElideRight; text: card.store.job.name || ""; color: Ui.ink; font.pixelSize: 15; font.weight: Font.DemiBold }
            Text {
                id: percent
                objectName: "percent"
                anchors.right: parent.right; visible: card.active
                text: Math.floor((card.store.job.progress || 0) * 100) + "%"; color: Ui.ink; font.pixelSize: 14
            }
        }
        Bar { visible: card.active; width: parent.width; height: 6; value: card.store.job.progress || 0 }
        Text {
            width: parent.width; wrapMode: Text.Wrap
            text: card.store.job.error || (card.store.job.parts > 1 ? "Step " + card.store.job.part + " of " + card.store.job.parts + ": " : "")
                  + (card.store.job.step || "") + (card.store.job.detail ? " \u00b7 " + card.store.job.detail : "")
            color: card.store.job.error ? Ui.accentDark : Ui.soft; font.pixelSize: 13
        }
    }
    Btn {
        id: button
        anchors.right: parent.right; anchors.rightMargin: 16; anchors.verticalCenter: parent.verticalCenter
        text: card.active ? "Cancel" : "Dismiss"
        onClicked: card.active ? card.store.call(card.store.backend.cancelJob()) : card.store.job = ({})
    }
}
