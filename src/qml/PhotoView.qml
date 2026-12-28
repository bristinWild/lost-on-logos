import QtQuick

// A real 360 degree photo to look around in: drag or arrow keys to turn, wheel
// to zoom. Same outside face as StreetView, without the walking.
FocusScope {
    id: view
    property var photo: null            // {image: data URL, az}
    property real yaw: 0                // radians right of the photo's middle
    property real pitch: 0
    property real fov: 85               // degrees across
    readonly property bool canGo: false
    readonly property bool walked: false
    readonly property real headingNow: {
        var d = ((photo ? photo.az : 0) + yaw * 180 / Math.PI) % 360;
        return d < 0 ? d + 360 : d;
    }
    function go() {}
    function home() { yaw = 0; pitch = 0; fov = 85; }
    function turn(dx, dy) {
        var perPixel = fov * Math.PI / 180 / Math.max(1, width);
        yaw -= dx * perPixel;
        pitch = Math.max(-1.45, Math.min(1.45, pitch + dy * perPixel));
    }
    function zoom(factor) { fov = Math.max(30, Math.min(105, fov * factor)); }

    // Basecamp's sandbox shows pictures through its own provider; it keeps what
    // it is given until told otherwise, and these are big.
    readonly property bool sandboxed: typeof SandboxImages !== "undefined"
    property string held: ""
    onPhotoChanged: {
        picture.source = "";
        if (sandboxed && held) SandboxImages.release(held);
        held = "";
        home();
        if (!photo) return;
        if (sandboxed) held = SandboxImages.sourceFor(photo.image);
        picture.source = sandboxed ? held : photo.image;
    }

    Rectangle { anchors.fill: parent; color: "#2a2f3a" }
    Image {
        id: picture
        objectName: "picture"
        visible: false
        asynchronous: true
        cache: false
        smooth: true
    }

    // The real thing, on the graphics card.
    readonly property bool plain: GraphicsInfo.api === GraphicsInfo.Software || effect.status === ShaderEffect.Error
    ShaderEffect {
        id: effect
        anchors.fill: parent
        visible: !view.plain && picture.status === Image.Ready
        property var source: picture
        property real yaw: view.yaw
        property real pitch: view.pitch
        property real tanX: Math.tan(view.fov * Math.PI / 360)
        property real tanY: tanX * height / Math.max(1, width)
        fragmentShader: "shaders/pano.frag.qsb"
    }
    // Without one: the photo as a long strip. Bent at the edges, but playable.
    Item {
        id: strip
        anchors.fill: parent
        visible: view.plain && picture.status === Image.Ready
        clip: true
        readonly property real full: width * 360 / view.fov
        readonly property real at: {
            var x = (width / 2 - full * (0.5 + view.yaw / (2 * Math.PI))) % full;
            return x > 0 ? x - full : x;
        }
        Repeater {
            model: strip.visible ? 2 : 0
            Image {
                required property int index
                x: strip.at + index * strip.full
                y: strip.height / 2 - height / 2 + view.pitch * height / Math.PI
                width: strip.full; height: strip.full / 2
                source: picture.source
                asynchronous: true
            }
        }
    }
    Text {
        anchors.centerIn: parent
        visible: view.photo !== null && picture.status !== Image.Ready
        text: view.sandboxed && !view.held || picture.status === Image.Error ? "This photo can't be shown" : "Opening the photo\u2026"
        color: "#ffffff"; font.pixelSize: 15
    }

    QtObject { id: keys; property int turnBy: 0 }
    Timer { interval: 16; repeat: true; running: keys.turnBy !== 0; onTriggered: view.turn(keys.turnBy * 11, 0) }
    Keys.onPressed: function (e) {
        if (e.key === Qt.Key_Left || e.key === Qt.Key_A) keys.turnBy = 1;
        else if (e.key === Qt.Key_Right || e.key === Qt.Key_D) keys.turnBy = -1;
        else if (e.key === Qt.Key_Up || e.key === Qt.Key_W) view.zoom(0.88);
        else if (e.key === Qt.Key_Down || e.key === Qt.Key_S) view.zoom(1 / 0.88);
        else return;
        e.accepted = true;
    }
    Keys.onReleased: function (e) { if (!e.isAutoRepeat) keys.turnBy = 0; }
    onActiveFocusChanged: if (!activeFocus) keys.turnBy = 0

    MouseArea {
        anchors.fill: parent
        property real px: 0
        property real py: 0
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        onPressed: function (e) { px = e.x; py = e.y; view.forceActiveFocus(); }
        onPositionChanged: function (e) { view.turn(e.x - px, e.y - py); px = e.x; py = e.y; }
        onWheel: function (e) { view.zoom(Math.pow(0.9992, e.angleDelta.y || e.pixelDelta.y * 4)); }
    }
}
