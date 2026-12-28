import QtQuick

// One game: five streets, five guesses.
Item {
    id: game
    property var store: null
    property var info: null      // startGame()
    property var round: null     // currentRound()
    property var result: null    // guess()
    property var pin: null
    property string packId: ""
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
    Plate {
        id: status
        x: small ? 12 : 24; y: small ? 12 : 22
        width: facts.width + 40; height: 66 + depth; radius: 21; depth: 7
        Row {
            id: facts
            anchors.centerIn: parent
            spacing: 16
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6
                Title {
                    text: game.info ? game.info.name + (game.info.daily ? " \u00b7 daily" : "") : ""; font.pixelSize: 21; elide: Text.ElideRight
                    width: Math.min(implicitWidth, game.width - leave.width - points.width - 120)
                }
                Row {
                    spacing: 5
                    Accessible.role: Accessible.StaticText
                    Accessible.name: game.round ? "Round " + game.round.round + " of " + game.round.rounds : ""
                    Repeater {
                        model: game.round ? game.round.rounds : 0
                        Rectangle {
                            required property int index
                            width: 15; height: 15; radius: 8; border.width: 3; border.color: Ui.ink
                            color: index + 1 < game.round.round ? Ui.ink : index + 1 === game.round.round ? Ui.sun : Ui.card
                        }
                    }
                }
            }
            Rectangle { width: 3; height: 42; radius: 2; color: Ui.line; anchors.verticalCenter: parent.verticalCenter }
            Column {
                id: points
                anchors.verticalCenter: parent.verticalCenter
                Title { text: game.round ? Ui.thousands(game.result ? game.result.total : game.round.total) : ""; font.pixelSize: 25 }
                Label { text: "points"; font.pixelSize: 13 }
            }
        }
    }
    Btn { id: leave; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: small ? 12 : 22; height: 54; text: "Leave"; onClicked: game.leave() }

    // ── Compass and walking ──
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter; y: 24
        visible: game.width >= 900
        width: 250; height: 48; radius: 24; color: Ui.ink; clip: true
        Repeater {
            model: ["N", "", "NE", "", "E", "", "SE", "", "S", "", "SW", "", "W", "", "NW", ""]
            Item {
                required property int index
                required property string modelData
                readonly property real off: ((index * 22.5 - game.street.headingNow + 540) % 360) - 180
                x: 125 + off * 1.75; y: 24
                visible: Math.abs(off) < 62
                Title { anchors.centerIn: parent; text: parent.modelData; color: text === "N" ? Ui.sun : "#ffffff"; font.pixelSize: text === "N" ? 27 : text.length === 1 ? 19 : 14 }
                Rectangle { anchors.centerIn: parent; visible: parent.modelData === ""; width: 4; height: 11; radius: 2; color: "#7ea6f2" }
            }
        }
    }
    Row {
        anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: small ? 12 : 24
        anchors.bottomMargin: game.small ? panel.height + 24 : 28
        spacing: 12
        visible: !game.result
        Btn { objectName: "walk"; text: "\u2191  Walk"; height: 66; face: Ui.mint; visible: !game.onPhotos; enabled: drawnView.canGo; onClicked: { drawnView.go(9); game.street.forceActiveFocus(); } }
        Btn { text: "Back to start"; height: 66; width: implicitWidth * 0.9; visible: drawnView.walked && !game.onPhotos; onClicked: { drawnView.home(); drawnView.walked = false; game.street.forceActiveFocus(); } }
    }

    // ── The guess ──
    Plate {
        id: panel
        readonly property bool big: game.mapOpen || hover.hovered || game.pin !== null
        visible: !game.result && game.round !== null
        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: small ? 12 : 24
        width: game.small ? parent.width - 24 : big ? Math.min(640, parent.width * 0.55) : 360
        height: (game.small && !game.mapOpen ? 0 : big ? Math.min(470, parent.height * 0.6) : 230) + guessButton.height + 24 + depth
        Behavior on width { NumberAnimation { duration: 140 } }
        Behavior on height { NumberAnimation { duration: 140 } }
        HoverHandler { id: hover; enabled: !game.small }

        Rectangle {
            anchors { left: parent.left; right: parent.right; top: parent.top; bottom: guessButton.top; margins: 12 }
            visible: height > 40
            border.width: 3; border.color: Ui.ink; radius: 6; color: Ui.sea
            GuessMap {
                id: guessMap
                objectName: "guessMap"
                anchors.fill: parent; anchors.margins: 3
                data_: game.info
                pin: game.pin
                onPicked: function (lat, lon) { game.pin = { lat: lat, lon: lon }; }
            }
        }
        Btn {
            id: guessButton
            objectName: "guess"
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12 }
            height: 60
            solid: true
            enabled: !game.waiting && (game.pin !== null || (game.small && !game.mapOpen))
            text: game.pin ? "Guess here" : game.small && !game.mapOpen ? "Open the map" : "Click the map to place your pin"
            onClicked: game.pin ? game.send() : game.mapOpen = true
        }
    }

    // ── The answer ──
    Rectangle {
        anchors.fill: parent
        color: Ui.card
        visible: game.result !== null && !game.summary
        MouseArea { anchors.fill: parent } // the street is not for walking now

        GuessMap {
            id: answerMap
            anchors { left: parent.left; right: parent.right; top: parent.top; bottom: bar.top }
            locked: true
            data_: game.result ? game.info : null
            answers: game.result ? [game.result] : []
        }
        Rectangle {
            id: bar
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: content.implicitHeight + 44
            color: Ui.card
            Rectangle { width: parent.width; height: 5; color: Ui.ink }
            Image {
                id: pip
                readonly property int s: Math.min(320, bar.height * 1.2)
                visible: game.width >= 700
                width: s; height: s; anchors.bottom: parent.bottom
                x: content.x - s - 16
                source: game.result && game.result.score < 1500 ? "art/pip-lost.png" : "art/pip-glad.png"; smooth: true; mipmap: true
            }
            Column {
                id: content
                readonly property int room: pip.visible ? pip.s + 16 : 0
                x: room + Math.max(20, (parent.width - room - width) / 2)
                anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: 3
                width: Math.min(parent.width - room - 40, 780)
                spacing: 13
                BigText {
                    objectName: "score"
                    size: game.small ? 46 : 70; x: -5
                    text: game.result ? Ui.thousands(game.result.score) + " points" : ""
                }
                Bar { width: parent.width; value: game.result ? game.result.score / 5000 : 0; fill: !game.result || game.result.score >= 3500 ? Ui.good : game.result.score >= 1500 ? Ui.sun : Ui.red }
                Label {
                    width: parent.width; font.pixelSize: game.small ? 16 : 19
                    text: !game.result ? "" : (game.result.score >= 4500 ? "Spot on! " : game.result.score >= 3500 ? "So close! " : game.result.score >= 1500 ? "Not bad! " : "Pip is still lost. ")
                          + "You were in " + game.result.near + ", " + Ui.distance(game.result.distance) + " from your pin."
                }
                Flow {
                    width: parent.width; spacing: 18
                    Btn {
                        id: nextButton
                        objectName: "next"
                        height: 62; solid: true; enabled: !game.waiting
                        text: game.result && game.result.last ? "See the result" : "Next street"
                        onClicked: game.next()
                    }
                    Label {
                        objectName: "credit"
                        visible: game.result !== null && !!game.result.credit
                        width: content.width > 560 ? content.width - nextButton.width - 18 : content.width; height: Math.max(implicitHeight, content.width > 560 ? 56 : 0); verticalAlignment: Text.AlignVCenter
                        readonly property var c: game.result && game.result.credit ? game.result.credit : ({})
                        text: "Photo: " + (c.by || "") + ", " + Ui.licence(c.licence) + ", from Panoramax (" + (c.from || "") + "), " + (c.day || "") + ". Resized."
                        textFormat: Text.PlainText; font.pixelSize: 13
                    }
                }
            }
        }
    }

    ResultScreen {
        anchors.fill: parent
        visible: game.result !== null && game.summary
        info: game.info; result: game.result; packId: game.packId
        onAgain: game.again()
        onLeave: game.leave()
    }
}
