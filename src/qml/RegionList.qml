import QtQuick

// Maps to get: a heading and its regions, the first few until asked for all.
Column {
    id: section
    property var store: null
    property string title: ""
    property string note: ""
    property var regions: []
    property bool all: false
    property bool open: false
    readonly property int few: 8
    readonly property bool cut: !all && !open && regions.length > few + 2

    visible: regions.length > 0
    spacing: 10

    Item {
        width: parent.width; height: heading.height + 8
        Text { id: heading; anchors.bottom: parent.bottom; text: section.title; color: Ui.ink; font.pixelSize: 16; font.weight: Font.DemiBold }
        Text { anchors.baseline: heading.baseline; anchors.left: heading.right; anchors.leftMargin: 8; text: section.regions.length; color: Ui.soft; font.pixelSize: 14 }
    }
    Text { width: parent.width; wrapMode: Text.Wrap; text: section.note; color: Ui.soft; font.pixelSize: 13 }
    Rectangle {
        width: parent.width; height: list.height + 2; radius: Ui.radius; color: Ui.card; border.color: Ui.line
        Column {
            id: list
            x: 1; y: 1; width: parent.width - 2
            Repeater {
                model: section.cut ? section.regions.slice(0, section.few) : section.regions
                Item {
                    id: row
                    required property var modelData
                    required property int index
                    readonly property bool busy: section.store.job.active === true && section.store.job.region === modelData.path
                    width: list.width; height: 50
                    Rectangle { visible: row.index > 0; x: 16; width: parent.width - 32; height: 1; color: Ui.line }
                    Text {
                        x: 16; anchors.verticalCenter: parent.verticalCenter; width: parent.width - side.width - 40; elide: Text.ElideRight
                        text: row.modelData.name; color: Ui.ink; font.pixelSize: 15
                    }
                    Row {
                        id: side
                        anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter; spacing: 12
                        Text { visible: !row.busy; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 13; text: row.modelData.registered ? "on Logos" : ""; color: Ui.good }
                        Text {
                            visible: !row.busy
                            anchors.verticalCenter: parent.verticalCenter; color: Ui.soft; font.pixelSize: 13
                            text: row.modelData.size ? Ui.size(row.modelData.size + (row.modelData.photosSize || 0)) : ""
                        }
                        Btn { visible: !row.busy; height: 32; text: "Get"; enabled: section.store.job.active !== true; onClicked: section.store.call(section.store.backend.getRegion(row.modelData.path)) }
                        Bar { visible: row.busy; anchors.verticalCenter: parent.verticalCenter; width: 130; height: 6; value: section.store.job.progress || 0 }
                        Text { visible: row.busy; width: 36; horizontalAlignment: Text.AlignRight; text: Math.floor((section.store.job.progress || 0) * 100) + "%"; color: Ui.ink; font.pixelSize: 13 }
                    }
                }
            }
        }
    }
    Btn { visible: section.cut; text: "Show all " + section.regions.length; onClicked: section.open = true }
}
