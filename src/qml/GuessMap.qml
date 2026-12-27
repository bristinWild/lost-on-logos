import QtQuick

// The map to guess on: drag to move, wheel or +/- to zoom, click to place the
// pin. With `answers` set it shows guesses joined to the true places instead.
Item {
    id: map
    property var data_: null            // {box: [w, s, e, n], lines, places}
    property var pin: null              // {lat, lon}
    property var answers: []            // [{lat, lon, guessLat, guessLon}]
    property bool locked: false
    signal picked(real lat, real lon)

    // View: centre in degrees, scale in pixels per degree of latitude.
    property real cLat: 0
    property real cLon: 0
    property real scale_: 1
    property real k: 1                  // cos(latitude): keeps shapes right
    property var shapes: []

    clip: true
    onData_Changed: { index(); fit(); }
    onWidthChanged: if (!touched) fit(); else canvas.requestPaint()
    onHeightChanged: if (!touched) fit(); else canvas.requestPaint()
    onPinChanged: canvas.requestPaint()
    onAnswersChanged: { if (answers.length) focusAnswers(); canvas.requestPaint(); }
    property bool touched: false

    function index() {
        var out = [];
        if (data_) data_.lines.forEach(function (l) {
            var a = 1e9, b = 1e9, c = -1e9, d = -1e9, p = l.p;
            for (var i = 0; i < p.length; i += 2) { a = Math.min(a, p[i]); c = Math.max(c, p[i]); b = Math.min(b, p[i + 1]); d = Math.max(d, p[i + 1]); }
            out.push({ k: l.k, p: p, a: a / 1e5, b: b / 1e5, c: c / 1e5, d: d / 1e5 });
        });
        shapes = out;
    }
    function fitTo(w, s, e, n) {
        cLat = (s + n) / 2; cLon = (w + e) / 2;
        k = Math.max(0.05, Math.cos(cLat * Math.PI / 180));
        if (width > 0 && height > 0) scale_ = Math.min(height / Math.max(1e-6, n - s), width / Math.max(1e-6, (e - w) * k)) * 0.94;
        canvas.requestPaint();
    }
    function fit() { if (data_) { touched = false; fitTo(data_.box[0], data_.box[1], data_.box[2], data_.box[3]); } }
    function focusAnswers() {
        var w = 1e9, s = 1e9, e = -1e9, n = -1e9;
        answers.forEach(function (a) {
            w = Math.min(w, a.lon, a.guessLon); e = Math.max(e, a.lon, a.guessLon);
            s = Math.min(s, a.lat, a.guessLat); n = Math.max(n, a.lat, a.guessLat);
        });
        var py = Math.max((n - s) * 0.35, minSpan()), px = Math.max((e - w) * 0.35, minSpan() / k);
        fitTo(w - px, s - py, e + px, n + py);
        touched = true;
    }
    function minSpan() { return data_ ? Math.max(0.01, (data_.box[3] - data_.box[1]) * 0.03) : 0.05; }
    function toX(lon) { return width / 2 + (lon - cLon) * k * scale_; }
    function toY(lat) { return height / 2 - (lat - cLat) * scale_; }
    function zoom(factor, x, y) {
        var lon = cLon + (x - width / 2) / (k * scale_), lat = cLat - (y - height / 2) / scale_;
        var low = data_ ? Math.min(height / (data_.box[3] - data_.box[1]), width / ((data_.box[2] - data_.box[0]) * k)) * 0.5 : 1;
        scale_ = Math.max(low, Math.min(60000, scale_ * factor));
        cLon = lon - (x - width / 2) / (k * scale_); cLat = lat + (y - height / 2) / scale_;
        touched = true;
        canvas.requestPaint();
    }

    readonly property var styles: ({
        w: ["#a9cbe0", 1.4, 0], c: ["#7fa9c4", 1.6, 0], a: ["#cfc6d6", 1, 0], b: ["#a08fb0", 1.8, 0],
        t: ["#ece6d8", 1, 900], s: ["#eadfb8", 1.3, 260], p: ["#efcf86", 1.7, 0], m: ["#e6a15c", 2.4, 0]
    })

    Canvas {
        id: canvas
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onPaint: {
            var ctx = getContext("2d"), W = width, H = height;
            ctx.fillStyle = "#fbfaf6"; ctx.fillRect(0, 0, W, H);
            if (!map.data_) return;
            var w = map.cLon - W / 2 / (map.k * map.scale_), e = 2 * map.cLon - w, s = map.cLat - H / 2 / map.scale_, n = 2 * map.cLat - s;
            ctx.lineJoin = "round"; ctx.lineCap = "round";
            ["w", "c", "a", "t", "s", "p", "m", "b"].forEach(function (kind) {
                var st = map.styles[kind];
                if (map.scale_ < st[2]) return;
                ctx.strokeStyle = st[0]; ctx.lineWidth = st[1] * (map.scale_ > 3000 ? 1.8 : 1);
                ctx.beginPath();
                map.shapes.forEach(function (l) {
                    if (l.k !== kind || l.a > e || l.c < w || l.b > n || l.d < s) return;
                    if (Math.max((l.c - l.a) * map.k, l.d - l.b) * map.scale_ < 1.5) return;
                    var px = 1e9, py = 1e9;
                    for (var i = 0; i < l.p.length; i += 2) {
                        var x = map.toX(l.p[i] / 1e5), y = map.toY(l.p[i + 1] / 1e5);
                        if (i === 0) ctx.moveTo(x, y);
                        else if (i + 2 >= l.p.length || Math.abs(x - px) + Math.abs(y - py) > 1.5) ctx.lineTo(x, y);
                        else continue;
                        px = x; py = y;
                    }
                });
                ctx.stroke();
            });
            // Names, most important first, never on top of each other.
            var taken = [], shown = 0;
            ctx.textBaseline = "middle"; ctx.textAlign = "left";
            for (var i = 0; i < map.data_.places.length && shown < 60; ++i) {
                var p = map.data_.places[i], x = map.toX(p.at[0] / 1e5), y = map.toY(p.at[1] / 1e5);
                if (x < 0 || y < 0 || x > W || y > H) continue;
                var size = p.r >= 5 ? 13 : p.r === 4 ? 12 : 11;
                ctx.font = (p.r >= 5 ? "bold " : "") + size + "px sans-serif";
                var box = [x - 4, y - size * 0.75, x + 9 + ctx.measureText(p.n).width, y + size * 0.75], clash = false;
                for (var j = 0; j < taken.length && !clash; ++j) clash = box[0] < taken[j][2] && box[2] > taken[j][0] && box[1] < taken[j][3] && box[3] > taken[j][1];
                if (clash) continue;
                taken.push(box); ++shown;
                ctx.fillStyle = p.r >= 4 ? "#3a4050" : "#7b8090";
                ctx.beginPath(); ctx.arc(x, y, p.r >= 5 ? 3 : 2, 0, Math.PI * 2, false); ctx.fill();
                ctx.strokeStyle = "rgba(251,250,246,0.9)"; ctx.lineWidth = 3; ctx.strokeText(p.n, x + 6, y);
                ctx.fillText(p.n, x + 6, y);
            }
            map.answers.forEach(function (a) {
                var x1 = map.toX(a.guessLon), y1 = map.toY(a.guessLat), x2 = map.toX(a.lon), y2 = map.toY(a.lat);
                ctx.strokeStyle = "#1f2430"; ctx.lineWidth = 1.6;
                var len = Math.hypot(x2 - x1, y2 - y1), steps = Math.min(400, Math.floor(len / 8));
                ctx.beginPath();
                for (var q = 0; q < steps; ++q) {
                    ctx.moveTo(x1 + (x2 - x1) * q / steps, y1 + (y2 - y1) * q / steps);
                    ctx.lineTo(x1 + (x2 - x1) * (q + 0.55) / steps, y1 + (y2 - y1) * (q + 0.55) / steps);
                }
                ctx.stroke();
                marker(ctx, x1, y1, "#d9482b"); marker(ctx, x2, y2, "#2f8f5b");
            });
            if (map.pin && !map.answers.length) marker(ctx, map.toX(map.pin.lon), map.toY(map.pin.lat), "#d9482b");
        }
        function marker(ctx, x, y, colour) {
            ctx.fillStyle = colour; ctx.strokeStyle = "#ffffff"; ctx.lineWidth = 2;
            ctx.beginPath(); ctx.moveTo(x, y);
            ctx.lineTo(x - 7, y - 13); ctx.arc(x, y - 17, 8, Math.PI * 0.85, Math.PI * 2.15, false); ctx.closePath();
            ctx.fill(); ctx.stroke();
            ctx.fillStyle = "#ffffff"; ctx.beginPath(); ctx.arc(x, y - 17, 3, 0, Math.PI * 2, false); ctx.fill();
        }
    }
    MouseArea {
        anchors.fill: parent
        property real px: 0
        property real py: 0
        property bool dragged: false
        cursorShape: map.locked ? Qt.OpenHandCursor : Qt.CrossCursor
        onPressed: function (e) { px = e.x; py = e.y; dragged = false; }
        onPositionChanged: function (e) {
            if (!dragged && Math.hypot(e.x - px, e.y - py) < 5) return;
            dragged = true; map.touched = true;
            map.cLon -= (e.x - px) / (map.k * map.scale_); map.cLat += (e.y - py) / map.scale_;
            px = e.x; py = e.y;
            canvas.requestPaint();
        }
        onClicked: function (e) {
            if (dragged || map.locked) return;
            map.picked(map.cLat - (e.y - map.height / 2) / map.scale_, map.cLon + (e.x - map.width / 2) / (map.k * map.scale_));
        }
        onWheel: function (e) { map.zoom(Math.pow(1.0016, e.angleDelta.y || e.pixelDelta.y * 4), e.x, e.y); }
    }
    Column {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 8
        spacing: 4
        Btn { width: 30; height: 30; text: "+"; onClicked: map.zoom(1.7, map.width / 2, map.height / 2); Accessible.name: "Zoom in" }
        Btn { width: 30; height: 30; text: "\u2212"; onClicked: map.zoom(1 / 1.7, map.width / 2, map.height / 2); Accessible.name: "Zoom out" }
    }
    Text {
        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 5
        text: "\u00a9 OpenStreetMap contributors"
        color: Ui.soft; font.pixelSize: 9
    }
}
