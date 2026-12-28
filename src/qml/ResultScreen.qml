import QtQuick

// The end of a game: the total, and the five streets along the road.
Rectangle {
    id: end
    property var info: null
    property var result: null
    property string packId: ""
    signal again()
    signal leave()
    readonly property bool small: width < 860
    readonly property var stops: result && result.results ? result.results : []
    color: Ui.sky

    MouseArea { anchors.fill: parent; onWheel: function (e) { e.accepted = false; } }
    Flickable {
        anchors.fill: parent
        contentHeight: Math.max(height, sky.height + grass.wanted)
        boundsBehavior: Flickable.StopAtBounds

        Item {
            id: sky
            width: parent.width
            height: end.small ? words.height + 60 : Math.max(words.height + 70, end.height * 0.58)
            Image {
                visible: !end.small
                width: Math.min(400, sky.height * 0.9); height: width
                x: Math.max(10, (end.width - 1180) / 2); anchors.bottom: parent.bottom; anchors.bottomMargin: -width * 0.06
                source: end.result && end.info && end.result.total < end.info.rounds * 1500 ? "art/pip-lost.png" : "art/pip-glad.png"
                smooth: true; mipmap: true; z: 1
            }
            Column {
                id: words
                x: end.small ? 24 : Math.max(10, (end.width - 1180) / 2) + Math.min(400, sky.height * 0.9) + 20
                anchors.verticalCenter: parent.verticalCenter
                width: end.small ? parent.width - 48 : 500
                spacing: 12
                Title { width: parent.width; elide: Text.ElideRight; text: end.info ? end.info.name + (end.info.daily ? ", today's streets" : ", all five streets") : ""; font.pixelSize: 25 }
                BigText { x: -6; size: end.small ? 76 : 112; text: end.result ? Ui.thousands(end.result.total) : "" }
                Label {
                    width: parent.width; font.pixelSize: 19
                    text: !end.result || end.result.best === undefined ? "" : "of " + Ui.thousands(end.info.rounds * 5000) + " points. " + (end.result.record ? "Your best on this map so far!" : "Your best here is " + Ui.thousands(end.result.best) + ".")
                }
                Flow {
                    width: parent.width; spacing: 14
                    Btn { objectName: "again"; height: 66; solid: true; text: "Play again"; onClicked: end.again() }
                    Btn { height: 66; text: "Other maps"; onClicked: end.leave() }
                }
            }
            Image {
                visible: end.width >= 1080
                width: 300; height: 300; anchors.right: parent.right; anchors.rightMargin: Math.max(20, (end.width - 1180) / 2); y: 30
                source: end.packId ? Ui.tile(end.packId) : ""; fillMode: Image.PreserveAspectFit; smooth: true; mipmap: true
            }
        }
        Rectangle {
            id: grass
            readonly property int wanted: stops.height + 90
            y: sky.height; width: parent.width; height: Math.max(wanted, end.height - sky.height); color: Ui.grass
            Rectangle { width: parent.width; height: 5; color: Ui.ink }
            Rectangle { // the road behind the stops
                y: stops.y + 48; width: parent.width; height: 74; color: Ui.road; visible: !end.small
                Rectangle { width: parent.width; height: 5; color: Ui.ink }
                Rectangle { width: parent.width; height: 5; color: Ui.ink; anchors.bottom: parent.bottom }
                Row { anchors.verticalCenter: parent.verticalCenter; spacing: 20; Repeater { model: Math.ceil(end.width / 46); Rectangle { width: 26; height: 6; color: "#ffe27a" } } }
            }
            Grid {
                id: stops
                y: 44; anchors.horizontalCenter: parent.horizontalCenter
                columns: end.small ? (end.width >= 560 ? 3 : 2) : 5; spacing: 16
                Repeater {
                    model: end.stops
                    Plate {
                        id: stop
                        required property var modelData
                        width: (Math.min(end.width - 40, 1180) - (stops.columns - 1) * 16) / stops.columns; height: 172 + depth
                        radius: 24
                        Column {
                            x: 14; width: parent.width - 28; y: 16; spacing: 8
                            Title { width: parent.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; text: stop.modelData.near; font.pixelSize: 20 }
                            Title { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: Ui.thousands(stop.modelData.score); font.pixelSize: 37 }
                            Bar { width: parent.width; height: 20; value: stop.modelData.score / 5000; fill: stop.modelData.score >= 3500 ? Ui.good : stop.modelData.score >= 1500 ? Ui.sun : Ui.red }
                            Label { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: Ui.distance(stop.modelData.distance) + " away"; font.pixelSize: 15 }
                        }
                    }
                }
            }
        }
    }
}
