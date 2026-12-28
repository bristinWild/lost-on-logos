import QtQuick

// Maps to get: a heading and its regions as toys, the first few until asked for all.
Column {
    id: section
    property var store: null
    property string title: ""
    property string note: ""
    property var regions: []
    property bool all: false
    property bool open: false
    property color edge: Ui.ink
    readonly property int across: Math.max(2, Math.floor(width / 235))
    readonly property int few: Math.max(6, across * 2)
    readonly property bool cut: !all && !open && regions.length > few + 2
    property bool keep: false           // stays when a search finds nothing in it
    default property alias beside: extra.data

    visible: regions.length > 0 || keep
    spacing: 18

    Item {
        width: parent.width; height: words.height + (extra.below ? extra.height + 12 : 0)
        Column {
            id: words
            width: extra.below ? parent.width : parent.width - extra.width - 20
            spacing: 4
            Title { text: section.title }
            Label { width: parent.width; text: section.regions.length ? section.note : section.all ? "No map by that name here." : "You have all of these." }
        }
        Item {
            id: extra
            readonly property bool below: section.width < 620 && children.length > 0
            width: children.length ? (below ? parent.width : 290) : 0; height: children.length ? 50 : 0
            anchors.right: parent.right; anchors.bottom: parent.bottom
        }
    }
    Grid {
        width: parent.width; columns: section.across; rowSpacing: 26
        Repeater {
            model: section.cut ? section.regions.slice(0, section.few) : section.regions
            Column {
                id: toy
                required property var modelData
                readonly property bool busy: section.store.job.active === true && section.store.job.region === modelData.path
                width: section.width / section.across
                spacing: 3
                Image {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(190, parent.width); height: width * 0.86; fillMode: Image.PreserveAspectFit
                    source: Ui.tile(toy.modelData.path); asynchronous: true; smooth: true; mipmap: true
                    y: hover.hovered ? -4 : 0
                    scale: hover.hovered ? 1.06 : 1
                    Behavior on scale { NumberAnimation { duration: 120 } }
                    HoverHandler { id: hover }
                }
                Title {
                    anchors.horizontalCenter: parent.horizontalCenter; width: parent.width - 12; horizontalAlignment: Text.AlignHCenter
                    text: toy.modelData.name; font.pixelSize: 22; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 13
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter; width: parent.width; height: 24; horizontalAlignment: Text.AlignHCenter; font.pixelSize: 14
                    readonly property string big: toy.modelData.size ? Ui.size(toy.modelData.size + (toy.modelData.photosSize || 0)) : ""
                    text: (toy.modelData.registered ? "on Logos" : "") + (toy.modelData.registered && big ? " \u00b7 " : "") + big
                }
                Btn {
                    visible: !toy.busy
                    anchors.horizontalCenter: parent.horizontalCenter; width: 88
                    text: "Get"; edge: section.edge; enabled: section.store.job.active !== true
                    Accessible.name: "Get " + toy.modelData.name
                    onClicked: section.store.call(section.store.backend.getRegion(toy.modelData.path))
                }
                Bar {
                    visible: toy.busy
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 150; height: 44; fill: Ui.sun; value: section.store.job.progress || 0
                    Title { anchors.centerIn: parent; text: Math.floor((section.store.job.progress || 0) * 100) + "%"; font.pixelSize: 20 }
                }
            }
        }
    }
    Btn {
        visible: section.cut; anchors.horizontalCenter: parent.horizontalCenter
        height: 52; face: Ui.mint; edge: section.edge
        text: "Show all " + section.regions.length; onClicked: section.open = true
    }
}
