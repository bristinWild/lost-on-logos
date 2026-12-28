import QtQuick

// Maps you have, maps you can get.
Item {
    id: home
    property var store: null
    signal play(string id, bool daily, bool photos)
    property string filter: ""
    property string removing: ""

    readonly property var shown: {
        var f = filter.trim().toLowerCase();
        return store.regions.filter(function (r) { return !r.installed && (!f || (r.name + " " + r.path).toLowerCase().indexOf(f) >= 0); })
            .sort(function (a, b) { return (b.registered ? 1 : 0) - (a.registered ? 1 : 0) || (a.name < b.name ? -1 : 1); });
    }

    Rectangle { anchors.fill: parent; color: Ui.paper }
    Flickable {
        anchors.fill: parent
        contentHeight: page.height + 80
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: page
            y: 40
            width: Math.min(parent.width - 40, 720)
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 14

            Text { text: "Lost on Logos"; color: Ui.ink; font.pixelSize: 34; font.weight: Font.Bold }
            Text {
                width: parent.width; wrapMode: Text.Wrap; lineHeight: 1.3
                text: "You wake up in a street somewhere. Look around, walk a little, read the signs, and find yourself on the map."
                color: Ui.soft; font.pixelSize: 15
            }

            // Something is being prepared, or it failed.
            Rectangle {
                visible: store.job.active === true || !!store.job.error
                width: parent.width; height: jobBox.implicitHeight + 28; radius: Ui.radius; color: Ui.card; border.color: Ui.line
                Column {
                    id: jobBox
                    x: 16; y: 14; width: parent.width - 32 - jobBtn.width - 12
                    spacing: 6
                    Text { width: parent.width; elide: Text.ElideRight; text: store.job.name || ""; color: Ui.ink; font.pixelSize: 15; font.weight: Font.DemiBold }
                    Text {
                        width: parent.width; wrapMode: Text.Wrap
                        text: store.job.error || (store.job.step || "") + (store.job.detail ? " \u00b7 " + store.job.detail : "")
                        color: store.job.error ? Ui.accentDark : Ui.soft; font.pixelSize: 13
                    }
                    Rectangle {
                        visible: store.job.active === true
                        width: parent.width; height: 4; radius: 2; color: Ui.line; clip: true
                        Rectangle {
                            id: fill
                            readonly property bool known: store.job.progress >= 0
                            height: 4; radius: 2; color: Ui.accent
                            width: known ? parent.width * store.job.progress : parent.width * 0.25
                            x: known ? 0 : slide.at * parent.width * 0.75
                            QtObject { id: slide; property real at: 0 }
                            SequentialAnimation {
                                running: store.job.active === true && !fill.known; loops: Animation.Infinite
                                NumberAnimation { target: slide; property: "at"; from: 0; to: 1; duration: 900; easing.type: Easing.InOutQuad }
                                NumberAnimation { target: slide; property: "at"; from: 1; to: 0; duration: 900; easing.type: Easing.InOutQuad }
                            }
                        }
                    }
                }
                Btn {
                    id: jobBtn
                    anchors.right: parent.right; anchors.rightMargin: 14; anchors.verticalCenter: parent.verticalCenter
                    text: store.job.active ? "Cancel" : "Dismiss"
                    onClicked: store.job.active ? store.call(store.backend.cancelJob()) : store.job = ({})
                }
            }

            Text { visible: store.packs.length > 0; topPadding: 12; text: "Your maps"; color: Ui.ink; font.pixelSize: 18; font.weight: Font.DemiBold }
            Repeater {
                model: store.packs
                Rectangle {
                    id: pack
                    required property var modelData
                    width: page.width; height: more.visible ? 122 : 74; radius: Ui.radius; color: Ui.card; border.color: Ui.line
                    readonly property bool photos: modelData.photos > 0
                    Column {
                        x: 16; y: 37 - height / 2; spacing: 4
                        width: parent.width - buttons.width - 44
                        Text { width: parent.width; elide: Text.ElideRight; text: pack.modelData.name; color: Ui.ink; font.pixelSize: 16; font.weight: Font.DemiBold }
                        Text {
                            width: parent.width; elide: Text.ElideRight; color: Ui.soft; font.pixelSize: 13
                            readonly property int best: pack.photos ? pack.modelData.photoBest : pack.modelData.best
                            readonly property int today: pack.photos ? pack.modelData.photoToday : pack.modelData.today
                            text: (pack.photos ? pack.modelData.photos + " photos" : pack.modelData.spots + " places")
                                  + (best > 0 ? " \u00b7 best " + Ui.thousands(best) : "")
                                  + (today >= 0 ? " \u00b7 today " + Ui.thousands(today) : "")
                                  + (pack.modelData.version ? " \u00b7 map of " + Ui.date(pack.modelData.version) : "")
                                  + (pack.modelData.source ? " from " + pack.modelData.source : "")
                        }
                    }
                    Row {
                        id: buttons
                        anchors.right: parent.right; anchors.rightMargin: 14; y: 37 - height / 2
                        spacing: 8
                        Btn {
                            visible: home.removing !== pack.modelData.id
                            text: "Remove"; onClicked: home.removing = pack.modelData.id
                        }
                        Btn {
                            visible: home.removing === pack.modelData.id
                            text: "Really remove?"
                            onClicked: { home.removing = ""; store.call(store.backend.removePack(pack.modelData.id)); }
                        }
                        Btn { text: "Daily"; onClicked: home.play(pack.modelData.id, true, pack.photos) }
                        Btn { objectName: "play"; solid: true; text: "Play"; onClicked: home.play(pack.modelData.id, false, pack.photos) }
                    }
                    Item {
                        id: more
                        visible: pack.photos || pack.modelData.photosToGet > 0
                        x: 16; y: 74; width: parent.width - 30; height: 36
                        Rectangle { y: -4; width: parent.width; height: 1; color: Ui.line }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: 4
                            width: parent.width - moreButton.width - 12; elide: Text.ElideRight
                            text: pack.photos ? "Playing on real 360\u00b0 photos" : pack.modelData.photosToGet + " real 360\u00b0 street photos, " + Ui.size(pack.modelData.photosSize) + ", from Panoramax"
                            color: Ui.soft; font.pixelSize: 13
                        }
                        Btn {
                            id: moreButton
                            objectName: "photos"
                            height: 30; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: 4
                            text: pack.photos ? "Play drawn streets" : "Get photos"
                            enabled: pack.photos || store.job.active !== true
                            onClicked: pack.photos ? home.play(pack.modelData.id, false, false) : store.call(store.backend.getPhotos(pack.modelData.id))
                        }
                    }
                }
            }

            Item {
                width: parent.width; height: 48
                Text { anchors.bottom: parent.bottom; text: store.packs.length ? "Get another map" : "Get your first map"; color: Ui.ink; font.pixelSize: 18; font.weight: Font.DemiBold }
                Field { anchors.right: parent.right; anchors.bottom: parent.bottom; width: Math.min(240, parent.width * 0.45); hint: "Search countries"; onTextChanged: home.filter = text }
            }
            Text {
                width: parent.width; wrapMode: Text.Wrap; lineHeight: 1.25; color: Ui.soft; font.pixelSize: 13
                text: "Maps marked \u201con Logos\u201d are registered on the Logos testnet and come from Logos Storage. If no storage node has one, or it isn't registered yet, it comes from Geofabrik. Either way its checksum is verified. After that you play offline."
            }
            Row {
                spacing: 10
                visible: store.regionsState !== "ready"
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: store.regionsState === "loading" || store.regionsState === "" ? "Reading the registry\u2026" : "Registry: " + store.regionsState
                    color: store.regionsState === "loading" || store.regionsState === "" ? Ui.soft : Ui.accentDark; font.pixelSize: 13
                    width: Math.min(implicitWidth, page.width - 110); wrapMode: Text.Wrap
                }
                Btn { visible: store.regionsState !== "loading" && store.regionsState !== ""; text: "Try again"; onClicked: store.call(store.backend.refreshRegions()) }
            }
            Rectangle {
                width: parent.width; height: list.height + 2; radius: Ui.radius; color: Ui.card; border.color: Ui.line
                visible: home.shown.length > 0
                Column {
                    id: list
                    x: 1; y: 1; width: parent.width - 2
                    Repeater {
                        model: home.shown
                        Item {
                            id: row
                            required property var modelData
                            required property int index
                            width: list.width; height: 50
                            Rectangle { visible: row.index > 0; x: 16; width: parent.width - 32; height: 1; color: Ui.line }
                            Text {
                                x: 16; anchors.verticalCenter: parent.verticalCenter
                                text: row.modelData.name; color: Ui.ink; font.pixelSize: 15
                            }
                            Row {
                                anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter; spacing: 12
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 13
                                    text: row.modelData.registered ? "on Logos" : ""; color: Ui.good
                                }
                                Text { anchors.verticalCenter: parent.verticalCenter; text: row.modelData.size ? Ui.size(row.modelData.size) : ""; color: Ui.soft; font.pixelSize: 13 }
                                Btn { height: 32; text: "Get"; enabled: store.job.active !== true; onClicked: store.call(store.backend.getRegion(row.modelData.path)) }
                            }
                        }
                    }
                }
            }

            Text { topPadding: 12; text: "Use a map file"; color: Ui.ink; font.pixelSize: 18; font.weight: Font.DemiBold }
            Text {
                width: parent.width; wrapMode: Text.Wrap; color: Ui.soft; font.pixelSize: 13
                text: "Any OpenStreetMap extract ending in .osm.pbf works, for example your own state or city."
            }
            Row {
                width: parent.width; spacing: 8
                Field { id: file; width: parent.width - add.width - 8; hint: "Path to the file"; onAccepted: add.clicked() }
                Btn {
                    id: add
                    text: "Add"; enabled: file.text.trim() !== "" && store.job.active !== true
                    onClicked: store.call(store.backend.importFile(file.text, ""), function () { file.text = ""; })
                }
            }
            Text {
                topPadding: 16; width: parent.width; wrapMode: Text.Wrap; color: Ui.soft; font.pixelSize: 12
                text: "Map data \u00a9 OpenStreetMap contributors, ODbL. Photos from Panoramax, credited after each guess. Lost on Logos " + (store.backend ? store.backend.appVersion : "")
            }
        }
    }
}
