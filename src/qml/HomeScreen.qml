import QtQuick

// Maps you have, maps you can get.
Item {
    id: home
    property var store: null
    signal play(string id, bool daily, bool photos)
    property string filter: ""
    property string removing: ""
    property string opened: ""          // the map whose other buttons are out

    readonly property bool small: width < 760
    readonly property int side: small ? 20 : 48
    readonly property int wide: Math.min(width - side * 2, 1120)
    readonly property var newest: store.packs.length ? store.packs[0] : null

    function matching(withPhotos) {
        var f = filter.trim().toLowerCase();
        return store.regions.filter(function (r) { return !r.installed && (r.photos > 0) === withPhotos && (!f || (r.name + " " + r.path).toLowerCase().indexOf(f) >= 0); })
            .sort(function (a, b) { return (b.registered ? 1 : 0) - (a.registered ? 1 : 0) || (a.name < b.name ? -1 : 1); });
    }

    Rectangle { anchors.fill: parent; color: Ui.paper }
    Flickable {
        id: page
        objectName: "page"
        anchors.fill: parent
        contentHeight: bands.height + (job.visible ? job.height + 24 : 0)
        boundsBehavior: Flickable.StopAtBounds
        NumberAnimation { id: glide; target: page; property: "contentY"; duration: 350; easing.type: Easing.InOutQuad }

        Column {
            id: bands
            width: parent.width

            // ── Pip, lost ──
            Rectangle {
                width: parent.width; height: hero.height + 5; color: Ui.sky
                Item {
                    id: hero
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: home.wide; height: home.small ? intro.height + town.height + 50 : Math.max(intro.height + 80, town.height + 20)
                    Column {
                        id: intro
                        y: home.small ? 24 : (hero.height - height) / 2
                        width: home.small ? parent.width : parent.width * 0.47
                        spacing: 20
                        BigText { x: -4; text: "Lost on\nLogos"; size: home.small ? 68 : Math.min(104, home.width * 0.085); Accessible.name: "Lost on Logos" }
                        Label { width: Math.min(parent.width, 430); font.pixelSize: home.small ? 17 : 20; text: "You wake up in a street somewhere. Look around, walk a little, read the signs, and find yourself on the map." }
                        Flow {
                            width: parent.width; spacing: 14
                            Btn {
                                height: 66; solid: true
                                width: Math.min(implicitWidth, intro.width)
                                text: home.newest ? "Get lost in " + home.newest.name : "Get your first map"
                                onClicked: {
                                    if (home.newest) { home.play(home.newest.id, false, home.newest.photos > 0); return; }
                                    glide.to = Math.min(sea.y + 10, page.contentHeight - page.height); glide.start();
                                }
                            }
                            Btn {
                                height: 66; visible: home.newest !== null; text: "Daily street"
                                onClicked: home.play(home.newest.id, true, home.newest.photos > 0)
                            }
                        }
                    }
                    Image {
                        id: town
                        width: home.small ? Math.min(parent.width, 380) : Math.min(560, parent.width * 0.52); height: width * 530 / 550
                        x: home.small ? (parent.width - width) / 2 : parent.width - width
                        anchors.bottom: parent.bottom; anchors.bottomMargin: home.small ? 0 : (hero.height - height) / 2
                        source: "art/hero.png"; asynchronous: true; smooth: true; mipmap: true
                        Accessible.role: Accessible.Graphic; Accessible.name: "Pip, a lost map pin, reading a map in a tiny town"
                    }
                }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 5; color: Ui.ink }
            }

            // ── The sea: your maps, and those with photos ──
            Rectangle {
                id: sea
                width: parent.width; height: islands.height + 84; color: Ui.sea
                Column {
                    id: islands
                    y: 40; width: home.wide; anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 20

                    Title { visible: store.packs.length > 0; text: "Your maps" }
                    Grid {
                        visible: store.packs.length > 0
                        width: parent.width; columns: home.wide >= 900 ? 2 : 1; columnSpacing: 22; rowSpacing: 22
                        Repeater {
                            model: store.packs
                            Plate {
                                id: pack
                                required property var modelData
                                readonly property bool photos: modelData.photos > 0
                                readonly property bool open: home.opened === modelData.id
                                readonly property int best: photos ? modelData.photoBest : modelData.best
                                readonly property int today: photos ? modelData.photoToday : modelData.today
                                width: (parent.width - (parent.columns - 1) * 22) / parent.columns
                                height: about.height + 40 + depth
                                Image {
                                    id: toy
                                    x: 14; anchors.verticalCenter: parent.verticalCenter
                                    width: home.small ? 96 : 146; height: width; fillMode: Image.PreserveAspectFit
                                    source: Ui.tile(pack.modelData.id); asynchronous: true; smooth: true; mipmap: true
                                }
                                Column {
                                    id: about
                                    x: toy.x + toy.width + 14; y: 18; width: parent.width - x - 18; spacing: 3
                                    Title { width: parent.width; elide: Text.ElideRight; text: pack.modelData.name; font.pixelSize: 27 }
                                    Label {
                                        width: parent.width; font.pixelSize: 15
                                        text: (pack.photos ? pack.modelData.photos + " real photos" : pack.modelData.spots + " drawn streets")
                                              + (pack.best > 0 ? " \u00b7 best " + Ui.thousands(pack.best) : "") + (pack.today >= 0 ? " \u00b7 today " + Ui.thousands(pack.today) : "")
                                    }
                                    Label {
                                        width: parent.width; font.pixelSize: 13; color: Ui.soft
                                        text: (pack.modelData.version ? "Map of " + Ui.date(pack.modelData.version) + ", " : "") + "from " + (pack.modelData.source || "a file")
                                    }
                                    Item { width: 1; height: 5 }
                                    Flow {
                                        width: parent.width; spacing: 9
                                        Btn { objectName: "play"; visible: !pack.open; solid: true; text: "Play"; width: 92; onClicked: home.play(pack.modelData.id, false, pack.photos) }
                                        Btn { visible: !pack.open; text: "Daily"; face: Ui.mint; onClicked: home.play(pack.modelData.id, true, pack.photos) }
                                        Btn { visible: pack.open && pack.photos; text: "Drawn streets"; face: Ui.mint; onClicked: home.play(pack.modelData.id, false, false) }
                                        Btn {
                                            visible: pack.open
                                            text: home.removing === pack.modelData.id ? "Really remove?" : "Remove"
                                            face: home.removing === pack.modelData.id ? "#ffb3ab" : Ui.card
                                            onClicked: {
                                                if (home.removing !== pack.modelData.id) { home.removing = pack.modelData.id; return; }
                                                home.removing = ""; home.opened = ""; store.call(store.backend.removePack(pack.modelData.id));
                                            }
                                        }
                                        Btn {
                                            text: pack.open ? "Close" : "\u2022\u2022\u2022"
                                            Accessible.name: pack.open ? "Close" : "More for " + pack.modelData.name
                                            onClicked: { home.removing = ""; home.opened = pack.open ? "" : pack.modelData.id; }
                                        }
                                        Btn {
                                            objectName: "photos"
                                            visible: !pack.open && !pack.photos && pack.modelData.photosToGet > 0
                                            text: "Get photos"; enabled: store.job.active !== true
                                            Accessible.name: "Get " + pack.modelData.photosToGet + " street photos, " + Ui.size(pack.modelData.photosSize)
                                            onClicked: store.call(store.backend.getPhotos(pack.modelData.id))
                                        }
                                    }
                                }
                            }
                        }
                    }
                    Item { width: 1; height: 10; visible: store.packs.length > 0 }

                    Row {
                        spacing: 12
                        visible: store.regionsState !== "ready"
                        Label {
                            readonly property bool waiting: store.regionsState === "loading" || store.regionsState === ""
                            anchors.verticalCenter: parent.verticalCenter
                            text: waiting ? "Reading the registry\u2026" : "Registry: " + store.regionsState
                            width: Math.min(implicitWidth, home.wide - 150)
                        }
                        Btn { visible: store.regionsState !== "loading" && store.regionsState !== ""; text: "Try again"; onClicked: store.call(store.backend.refreshRegions()) }
                    }
                    RegionList {
                        id: withPhotos
                        objectName: "withPhotos"
                        width: parent.width; store: home.store; all: home.filter.trim() !== ""
                        title: "With real photos"
                        note: "You stand inside real 360\u00b0 street photos. They come with the map."
                        regions: home.matching(true); keep: store.regions.length > 0
                        Field { width: parent.width; hint: "Search countries"; onTextChanged: home.filter = text }
                    }
                }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 5; color: Ui.ink }
            }

            // ── Paper: maps still only drawn ──
            Item {
                width: parent.width; height: sheet.height + 80
                Column {
                    id: sheet
                    y: 40; width: home.wide; anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 14
                    RegionList {
                        id: withoutPhotos
                        objectName: "withoutPhotos"
                        width: parent.width; store: home.store; all: home.filter.trim() !== ""
                        edge: Ui.pencil
                        title: "Without photos"
                        note: "The streets are drawn from the map. Nobody has shared enough open photos here yet."
                        regions: home.matching(false)
                    }
                    Item { width: 1; height: 12 }
                    Title { text: "Use a map file"; font.pixelSize: 25 }
                    Label { width: parent.width; font.pixelSize: 15; text: "Any OpenStreetMap extract ending in .osm.pbf works, for example your own state or city." }
                    Row {
                        width: parent.width; spacing: 12
                        Field { id: file; width: parent.width - add.width - 12; hint: "Path to the file"; onAccepted: add.clicked() }
                        Btn {
                            id: add
                            height: 54; solid: true
                            text: "Add"; enabled: file.text.trim() !== "" && store.job.active !== true
                            onClicked: store.call(store.backend.importFile(file.text, ""), function () { file.text = ""; })
                        }
                    }
                    Label {
                        topPadding: 16; width: parent.width; color: Ui.soft; font.pixelSize: 14
                        text: "Maps marked \u201con Logos\u201d are registered on the Logos testnet and come from Logos Storage. If no storage node has one, or it isn't registered yet, it comes from Geofabrik. Either way its checksum is verified, and after that you play offline."
                    }
                    Label {
                        width: parent.width; color: Ui.soft; font.pixelSize: 13
                        text: "Map data \u00a9 OpenStreetMap contributors, ODbL. Photos from Panoramax, credited after each guess. Country shapes from Natural Earth. Lost on Logos " + (store.backend ? store.backend.appVersion : "")
                    }
                }
            }
        }
    }

    // What is being prepared, or why it failed: always in sight.
    JobCard {
        id: job
        store: home.store
        anchors.bottom: parent.bottom; anchors.bottomMargin: 18
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width - 24, home.wide + 40)
    }
}
