import QtQuick

// Lost on Logos: the maps screen, and a game on top of it.
Item {
    id: root
    readonly property var backend: logos.module("lost_on_logos")
    property bool ready: false
    property string packId: ""
    property bool daily: false
    property bool photos: false

    Connections {
        target: logos
        function onViewModuleReadyChanged(name, isReady) { if (name === "lost_on_logos") root.ready = isReady && root.backend !== null; }
    }
    Component.onCompleted: ready = backend !== null && logos.isViewModuleReady("lost_on_logos")

    Store { id: store; backend: root.ready ? root.backend : null }

    function play(id, isDaily, onPhotos) {
        packId = id; daily = isDaily; photos = onPhotos;
        store.json(store.backend.startGame(id, isDaily, onPhotos), function (g) { game.begin(g); game.visible = true; }, store.fail);
    }

    Rectangle { anchors.fill: parent; color: Ui.paper }
    HomeScreen { anchors.fill: parent; visible: root.ready && !game.visible; store: store; onPlay: function (id, d, p) { root.play(id, d, p); } }
    GameScreen {
        id: game
        objectName: "game"
        anchors.fill: parent
        visible: false
        store: store
        onLeave: visible = false
        onAgain: root.play(root.packId, false, root.photos)
    }
    Text { anchors.centerIn: parent; visible: !root.ready; text: "Starting\u2026"; color: Ui.soft; font.pixelSize: 15 }

    // A message that goes away by itself.
    Rectangle {
        visible: store.message !== ""
        anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 24
        width: Math.min(note.implicitWidth + 32, parent.width - 40); height: note.height + 22; radius: 8; color: Ui.ink
        Text { id: note; anchors.centerIn: parent; width: Math.min(implicitWidth, root.width - 72); wrapMode: Text.Wrap; text: store.message; color: "#ffffff"; font.pixelSize: 14 }
        MouseArea { anchors.fill: parent; onClicked: store.message = "" }
        Timer { running: store.message !== ""; interval: 7000; onTriggered: store.message = "" }
    }
}
