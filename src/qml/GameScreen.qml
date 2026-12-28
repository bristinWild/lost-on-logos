import QtQuick

// One game: five streets, five guesses.
Item {
    id: game
    property var store: null
    property var info: null      // startGame()
    property var round: null     // currentRound()
    property var result: null    // guess()
    property var pin: null
    property bool summary: false
    property bool waiting: false
    signal leave()
    signal again()

    readonly property bool small: width < 760
    property bool mapOpen: false

    function begin(g) { info = g; summary = false; loadRound(); }
    function loadRound() {
        result = null; pin = null; mapOpen = false; waiting = true;
        store.json(store.backend.currentRound(), function (r) { game.waiting = false; game.round = r; guessMap.fit(); game.street.forceActiveFocus(); },
                   function (e) { game.waiting = false; store.fail(e); game.leave(); });
    }
    function send() {
        if (!pin || waiting || result) return;
        waiting = true;
        store.json(store.backend.guess(pin.lat, pin.lon), function (r) { game.waiting = false; game.result = r; },
                   function (e) { game.waiting = false; store.fail(e); });
    }
    function next() {
        if (waiting) return;
        if (result && result.last) { summary = true; return; }
        waiting = true;
        store.call(store.backend.nextRound(), function () { game.loadRound(); });
    }

    // The street: a photo, or drawn from the map.
    readonly property bool onPhotos: info !== null && info.photos === true
    readonly property var street: onPhotos ? photoView : drawnView
    PhotoView {
        id: photoView
        objectName: "photo"
        anchors.fill: parent
        visible: game.onPhotos
        focus: game.onPhotos
        photo: game.visible && game.round && game.round.photo ? game.round.photo : null
    }
    StreetView {
        id: drawnView
        objectName: "street"
        anchors.fill: parent
        visible: !game.onPhotos
        focus: !game.onPhotos
        scene: game.round && game.round.scene ? game.round.scene : null
    }

    // ── Status, top left ──
    Rectangle {
        x: 16; y: 16
        width: status.implicitWidth + 28; height: 44; radius: Ui.radius
        color: Ui.card
        Row {
            id: status
            anchors.centerIn: parent
            spacing: 14
            Text { text: game.info ? game.info.name + (game.info.daily ? " \u00b7 daily" : "") : ""; color: Ui.ink; font.pixelSize: 14; font.weight: Font.DemiBold }
            Text { text: game.round ? "Round " + game.round.round + " of " + game.round.rounds : ""; color: Ui.soft; font.pixelSize: 14 }
            Text { text: game.round ? Ui.thousands(game.result ? game.result.total : game.round.total) + " points" : ""; color: Ui.soft; font.pixelSize: 14 }
        }
    }
    Btn { anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 16; text: "Leave"; onClicked: game.leave() }

    // ── Compass and walking ──
    Rectangle {
        anchors.top: parent.top; anchors.horizontalCenter: parent.horizontalCenter; anchors.topMargin: 16
        visible: !game.small
        width: 200; height: 30; radius: 15; color: "#cc1f2430"; clip: true
        Repeater {
            model: ["N", "NE", "E", "SE", "S", "SW", "W", "NW"]
            Text {
                required property int index
                required property string modelData
                readonly property real off: ((index * 45 - game.street.headingNow + 540) % 360) - 180
                x: 100 + off * 1.6 - width / 2; anchors.verticalCenter: parent.verticalCenter
                visible: Math.abs(off) < 62
                text: modelData; color: modelData === "N" ? "#ff9b7f" : "#ffffff"
                font.pixelSize: modelData.length === 1 ? 14 : 10; font.weight: Font.DemiBold
            }
        }
    }
    Row {
        anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 16
        spacing: 8
        visible: !game.result
        Btn { objectName: "walk"; text: "\u2191  Walk"; visible: !game.onPhotos; enabled: drawnView.canGo; onClicked: { drawnView.go(9); game.street.forceActiveFocus(); } }
        Btn { text: "Back to start"; visible: drawnView.walked && !game.onPhotos; onClicked: { drawnView.home(); drawnView.walked = false; game.street.forceActiveFocus(); } }
    }

    // ── The guess ──
    Rectangle {
        id: panel
        readonly property bool big: game.mapOpen || hover.hovered || game.pin !== null
        visible: !game.result && game.round !== null
        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 16
        width: game.small ? parent.width - 32 : big ? Math.min(620, parent.width * 0.55) : 300
        height: (game.small && !game.mapOpen ? 0 : big ? Math.min(460, parent.height * 0.62) : 200) + guessButton.height + 16
        Behavior on width { NumberAnimation { duration: 140 } }
        Behavior on height { NumberAnimation { duration: 140 } }
        radius: Ui.radius; color: Ui.card
        HoverHandler { id: hover; enabled: !game.small }

        GuessMap {
            id: guessMap
            objectName: "guessMap"
            anchors { left: parent.left; right: parent.right; top: parent.top; bottom: guessButton.top; margins: 8 }
            visible: height > 40
            data_: game.info
            pin: game.pin
            onPicked: function (lat, lon) { game.pin = { lat: lat, lon: lon }; }
        }
        Btn {
            id: guessButton
            objectName: "guess"
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 8 }
            solid: true
            enabled: !game.waiting && (game.pin !== null || (game.small && !game.mapOpen))
            text: game.pin ? "Guess here" : game.small && !game.mapOpen ? "Open the map" : "Click the map to place your pin"
            onClicked: game.pin ? game.send() : game.mapOpen = true
        }
    }

    // ── The answer ──
    Rectangle {
        anchors.fill: parent
        color: Ui.paper
        visible: game.result !== null
        MouseArea { anchors.fill: parent } // the street is not for walking now

        GuessMap {
            id: answerMap
            anchors { left: parent.left; right: parent.right; top: parent.top; bottom: bar.top }
            locked: true
            data_: game.result ? game.info : null
            answers: !game.result ? [] : game.summary ? game.result.results : [game.result]
        }
        Rectangle {
            id: bar
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: content.implicitHeight + 40
            color: Ui.card
            Rectangle { width: parent.width; height: 1; color: Ui.line }

            Column {
                id: content
                anchors.centerIn: parent
                width: Math.min(parent.width - 32, 640)
                spacing: 12

                Text {
                    objectName: "score"
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: !game.result ? "" : Ui.thousands(game.summary ? game.result.total : game.result.score) + (game.summary ? " of " + Ui.thousands(game.info.rounds * 5000) : "") + " points"
                    color: Ui.ink; font.pixelSize: 30; font.weight: Font.Bold
                }
                Rectangle {
                    width: parent.width; height: 6; radius: 3; color: Ui.line
                    Rectangle {
                        height: 6; radius: 3; color: Ui.accent
                        width: !game.result ? 0 : parent.width * (game.summary ? game.result.total / (game.info.rounds * 5000) : game.result.score / 5000)
                        Behavior on width { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
                    }
                }
                Text {
                    visible: !game.summary
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
                    text: !game.result ? "" : "Your guess was " + Ui.distance(game.result.distance) + " away. You were in " + game.result.near + "."
                    color: Ui.soft; font.pixelSize: 15
                }
                Text {
                    objectName: "credit"
                    visible: !game.summary && game.result !== null && !!game.result.credit
                    width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
                    readonly property var c: game.result && game.result.credit ? game.result.credit : ({})
                    text: "Photo: " + (c.by || "") + ", " + Ui.licence(c.licence) + ", from Panoramax (" + (c.from || "") + "), " + (c.day || "") + ". Resized."
                    textFormat: Text.PlainText; color: Ui.soft; font.pixelSize: 12
                }
                Row {
                    visible: game.summary
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 8
                    Repeater {
                        model: game.summary && game.result ? game.result.results : []
                        Column {
                            required property var modelData
                            width: Math.min(118, (content.width - 32) / 5); spacing: 2
                            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; text: parent.modelData.near; color: Ui.ink; font.pixelSize: 13; font.weight: Font.DemiBold }
                            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: Ui.distance(parent.modelData.distance); color: Ui.soft; font.pixelSize: 12 }
                            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: Ui.thousands(parent.modelData.score); color: Ui.soft; font.pixelSize: 12 }
                        }
                    }
                }
                Text {
                    visible: game.summary
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: !game.result || !game.summary ? "" : game.result.record ? "Your best on this map so far" : "Your best on this map: " + Ui.thousands(game.result.best)
                    color: game.result && game.result.record ? Ui.good : Ui.soft; font.pixelSize: 14
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 10
                    Btn {
                        objectName: "next"
                        solid: true; enabled: !game.waiting
                        text: game.summary ? "Play again" : game.result && game.result.last ? "See the result" : "Next street"
                        onClicked: game.summary ? game.again() : game.next()
                    }
                    Btn { visible: game.summary; text: "Choose another map"; onClicked: game.leave() }
                }
            }
        }
    }
}
