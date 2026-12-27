import QtQuick
import "street.js" as Street

// The street around the player: drag or arrow keys to look, up/W or a click on
// the road to walk.
FocusScope {
    id: view
    property var scene: null
    property var model: null
    property var cam: ({ x: 0, y: 0, yaw: 0, look: 0 })
    property bool walked: false

    function heading() { var d = cam.yaw * 180 / Math.PI % 360; return d < 0 ? d + 360 : d; }
    property real headingNow: 0
    property bool canGo: false

    onSceneChanged: {
        glide.stop();
        model = scene ? Street.prepare(scene) : null;
        walked = false;
        home();
    }
    function home() {
        glide.stop();
        cam = { x: 0, y: 0, yaw: scene ? scene.yaw : 0, look: 0 };
        moved();
    }
    function moved() {
        headingNow = heading();
        canGo = model ? Street.walk(model, cam, 9) !== null : false;
        canvas.requestPaint();
    }
    function turn(dx, dy) {
        cam.yaw -= dx * Street.FOV / Math.max(1, width);
        cam.look = Math.max(-height * 0.3, Math.min(height * 0.6, cam.look + dy));
        moved();
    }
    function go(metres) {
        if (!model || glide.running) return;
        var to = Street.walk(model, cam, metres);
        if (!to) return;
        legFrom = { x: cam.x, y: cam.y };
        legTo = to;
        walked = true;
        glide.start();
    }

    QtObject { id: held; property int turnBy: 0 }
    Timer { interval: 16; repeat: true; running: held.turnBy !== 0; onTriggered: view.turn(held.turnBy * 11, 0) }
    Keys.onPressed: function (e) {
        if (e.key === Qt.Key_Left || e.key === Qt.Key_A) held.turnBy = 1;
        else if (e.key === Qt.Key_Right || e.key === Qt.Key_D) held.turnBy = -1;
        else if (e.key === Qt.Key_Up || e.key === Qt.Key_W) view.go(9);
        else if (e.key === Qt.Key_Down || e.key === Qt.Key_S) view.go(-9);
        else return;
        e.accepted = true;
    }
    Keys.onReleased: function (e) { if (!e.isAutoRepeat) held.turnBy = 0; }
    onActiveFocusChanged: if (!activeFocus) held.turnBy = 0

    property var legFrom: null
    property var legTo: null
    property real step: 0
    onStepChanged: if (legTo) {
        cam.x = legFrom.x + (legTo.x - legFrom.x) * step;
        cam.y = legFrom.y + (legTo.y - legFrom.y) * step;
        moved();
    }
    NumberAnimation {
        id: glide
        target: view; property: "step"; from: 0; to: 1; duration: 260; easing.type: Easing.InOutQuad
        onStopped: view.legTo = null
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d");
            if (view.model) Street.render(ctx, width, height, view.model, view.cam);
            else { ctx.fillStyle = "#dfe6ea"; ctx.fillRect(0, 0, width, height); }
        }
    }
    MouseArea {
        anchors.fill: parent
        property real px: 0
        property real py: 0
        property bool dragged: false
        cursorShape: pressed && dragged ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        onPressed: function (e) { px = e.x; py = e.y; dragged = false; view.forceActiveFocus(); }
        onPositionChanged: function (e) {
            if (!dragged && Math.hypot(e.x - px, e.y - py) < 5) return;
            dragged = true;
            view.turn(e.x - px, (e.y - py) * 0.8);
            px = e.x; py = e.y;
        }
        onClicked: if (!dragged) view.go(9)
    }
}
