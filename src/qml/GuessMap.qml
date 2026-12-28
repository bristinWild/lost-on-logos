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
    property var land: []               // rings of [lon, lat, ...] in 1/1000 degrees
    property var around: []              // the neighbours, in detail
    property var world: []               // everything else, roughly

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
        land = data_ && data_.land ? data_.land : [];
        world = data_ && data_.world ? data_.world : [];
        around = data_ && data_.around ? data_.around : [];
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

    // Zoomed far in, the land's simple shape would no longer meet the map's own coast.
    readonly property bool close: scale_ > 9000 && inLand(cLon * 1000, cLat * 1000)
    function inLand(x, y) {
        return land.some(function (p) {
            var hit = false;
            for (var i = 0, j = p.length - 2; i < p.length; j = i, i += 2)
                if ((p[i + 1] > y) !== (p[j + 1] > y) && x < (p[j] - p[i]) * (y - p[i + 1]) / (p[j + 1] - p[i + 1]) + p[i]) hit = !hit;
            return hit;
        });
    }

    readonly property var styles: ({
        w: ["#4bbcf0", 1.6, 0], c: ["#2a93cc", 1.4, 0], a: ["#4db53a", 1.2, 0], b: ["#1d2560", 2, 0],
        t: ["#c6efb0", 1, 900], s: ["#e6f7c9", 1.3, 260], p: ["#fff0a8", 1.9, 0], m: ["#ff9f45", 2.6, 0]
    })

    Canvas {
        id: canvas
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onPaint: {
            var ctx = getContext("2d"), W = width, H = height;
            var plain = map.close || !map.land.length;
            ctx.fillStyle = plain ? "#6fd44f" : "#4bbcf0"; ctx.fillRect(0, 0, W, H);
            if (!map.data_) return;
            ctx.lineJoin = "round"; ctx.lineCap = "round";
            if (!plain) {
                ctx.fillStyle = "#ffe08a";
                if (map.scale_ < 400) { trace(ctx, map.world, 0); ctx.fill(); }
                trace(ctx, map.around, 0); ctx.fill();
                var thick = Math.max(4, Math.min(10, H / 45)); // the land stands up
                trace(ctx, map.land, thick); ctx.strokeStyle = "#1d2560"; ctx.lineWidth = 5; ctx.stroke(); ctx.fillStyle = "#b8733f"; ctx.fill();
                trace(ctx, map.land, thick / 2); ctx.strokeStyle = "#b8733f"; ctx.lineWidth = 2; ctx.stroke(); ctx.fill();
                trace(ctx, map.land, 0); ctx.strokeStyle = "#1d2560"; ctx.lineWidth = 4; ctx.stroke();
                ctx.fillStyle = "#6fd44f"; ctx.fill(); ctx.strokeStyle = "#b5ec9f"; ctx.lineWidth = 1.5; ctx.stroke();
            }
            var w = map.cLon - W / 2 / (map.k * map.scale_), e = 2 * map.cLon - w, s = map.cLat - H / 2 / map.scale_, n = 2 * map.cLat - s;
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
            // Names, most important first, never on top of each other or the pins.
            var taken = [], shown = 0;
            pins().forEach(function (q) { taken.push([q[0] - 26, q[1] - 62, q[0] + 30, q[1] + 6]); });
            ctx.textBaseline = "middle"; ctx.textAlign = "left";
            for (var i = 0; i < map.data_.places.length && shown < 60; ++i) {
                var p = map.data_.places[i], x = map.toX(p.at[0] / 1e5), y = map.toY(p.at[1] / 1e5);
                if (x < 0 || y < 0 || x > W || y > H) continue;
                var size = p.r >= 5 ? 14 : p.r === 4 ? 13 : 12;
                ctx.font = "bold " + size + "px '" + Ui.body + "'";
                var box = [x - 5, y - size * 0.75, x + 11 + ctx.measureText(p.n).width, y + size * 0.75], clash = false;
                for (var j = 0; j < taken.length && !clash; ++j) clash = box[0] < taken[j][2] && box[2] > taken[j][0] && box[1] < taken[j][3] && box[3] > taken[j][1];
                if (clash) continue;
                taken.push(box); ++shown;
                ctx.strokeStyle = "rgba(255,255,255,0.72)"; ctx.lineWidth = 3.5; ctx.strokeText(p.n, x + 8, y);
                ctx.fillStyle = "#1d2560"; ctx.fillText(p.n, x + 8, y);
                ctx.beginPath(); ctx.arc(x, y, p.r >= 5 ? 4.5 : 3.2, 0, Math.PI * 2, false);
                ctx.fillStyle = "#ffffff"; ctx.fill(); ctx.strokeStyle = "#1d2560"; ctx.lineWidth = p.r >= 5 ? 2.6 : 1.8; ctx.stroke();
            }
            map.answers.forEach(function (a) {
                var x1 = map.toX(a.guessLon), y1 = map.toY(a.guessLat), x2 = map.toX(a.lon), y2 = map.toY(a.lat);
                var bend = 0.18, mx = (x1 + x2) / 2 - (y2 - y1) * bend, my = (y1 + y2) / 2 + (x2 - x1) * bend;
                ctx.beginPath(); ctx.moveTo(x1, y1); ctx.quadraticCurveTo(mx, my, x2, y2);
                ctx.strokeStyle = "#1d2560"; ctx.lineWidth = 10; ctx.stroke();
                ctx.fillStyle = "#ffffff";
                var dots = Math.min(300, Math.floor(Math.hypot(x2 - x1, y2 - y1) / 13));
                for (var q = 1; q < dots; ++q) {
                    var t = q / dots, u = 1 - t;
                    ctx.beginPath(); ctx.arc(u * u * x1 + 2 * u * t * mx + t * t * x2, u * u * y1 + 2 * u * t * my + t * t * y2, 2.4, 0, Math.PI * 2, false); ctx.fill();
                }
            });
            map.answers.forEach(function (a) {
                var x1 = map.toX(a.guessLon), y1 = map.toY(a.guessLat), x2 = map.toX(a.lon), y2 = map.toY(a.lat);
                flag(ctx, x2, y2); marker(ctx, x1, y1);
                if (map.answers.length > 1) return;
                plate(ctx, "Your guess", x1, y1 - 36, x1 < x2 ? -1 : 1, 24);
                if (a.near) plate(ctx, a.near, x2, y2 - 44, x1 < x2 ? 1 : -1, x1 < x2 ? 44 : 14);
            });
            if (map.pin && !map.answers.length) marker(ctx, map.toX(map.pin.lon), map.toY(map.pin.lat));
        }
        function pins() {
            var out = map.pin && !map.answers.length ? [[map.toX(map.pin.lon), map.toY(map.pin.lat)]] : [];
            map.answers.forEach(function (a) { out.push([map.toX(a.guessLon), map.toY(a.guessLat)], [map.toX(a.lon), map.toY(a.lat)]); });
            return out;
        }
        function trace(ctx, rings, down) {
            ctx.beginPath();
            rings.forEach(function (p) {
                var px = 1e9, py = 1e9;
                for (var i = 0; i < p.length; i += 2) {
                    var x = map.toX(p[i] / 1000), y = map.toY(p[i + 1] / 1000) + down;
                    if (i === 0) ctx.moveTo(x, y);
                    else if (Math.abs(x - px) + Math.abs(y - py) > 1.5) ctx.lineTo(x, y);
                    else continue;
                    px = x; py = y;
                }
                ctx.closePath();
            });
        }
        // Pip, small, standing on (x, y).
        function marker(ctx, x, y) {
            ctx.beginPath(); ctx.moveTo(x, y);
            ctx.bezierCurveTo(x - 3, y - 11, x - 19, y - 20, x - 19, y - 36);
            ctx.arc(x, y - 36, 19, Math.PI, Math.PI * 2, false);
            ctx.bezierCurveTo(x + 19, y - 20, x + 3, y - 11, x, y); ctx.closePath();
            ctx.strokeStyle = "#1d2560"; ctx.lineWidth = 6; ctx.stroke(); ctx.fillStyle = "#ff5548"; ctx.fill();
            ctx.beginPath(); ctx.arc(x, y - 36, 10.5, 0, Math.PI * 2, false); ctx.lineWidth = 4; ctx.stroke(); ctx.fillStyle = "#fff6e6"; ctx.fill();
            ctx.fillStyle = "#1d2560";
            [-4, 4].forEach(function (o) { ctx.beginPath(); ctx.arc(x + o, y - 37, 2.3, 0, Math.PI * 2, false); ctx.fill(); });
        }
        function flag(ctx, x, y) {
            ctx.strokeStyle = "#1d2560"; ctx.lineWidth = 7;
            ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x, y - 56); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(x + 2, y - 56); ctx.lineTo(x + 38, y - 56); ctx.lineTo(x + 29, y - 44); ctx.lineTo(x + 38, y - 32); ctx.lineTo(x + 2, y - 32); ctx.closePath();
            ctx.lineWidth = 6; ctx.stroke(); ctx.fillStyle = "#22a869"; ctx.fill();
        }
        // A name beside (x, y), on the side with room.
        function plate(ctx, text, x, y, way, gap) {
            ctx.font = "18px '" + Ui.big + "'"; ctx.textBaseline = "middle"; ctx.textAlign = "left";
            var w = ctx.measureText(text).width + 28, h = 36, left = way > 0 ? x + gap : x - gap - w;
            if (left < 8) left = Math.min(x + 44, width - w - 8);
            if (left + w > width - (y < 130 ? 66 : 8)) left = Math.max(8, x - 28 - w);
            y = Math.max(h / 2 + 6, Math.min(height - h / 2 - 6, y));
            ctx.beginPath(); ctx.roundedRect(left, y - h / 2, w, h, 12, 12);
            ctx.strokeStyle = "#1d2560"; ctx.lineWidth = 7; ctx.stroke(); ctx.fillStyle = "#ffffff"; ctx.fill();
            ctx.fillStyle = "#1d2560"; ctx.fillText(text, left + 14, y);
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
        anchors.margins: 9
        spacing: 5
        Btn { width: 44; height: 44; text: "+"; size: 30; onClicked: map.zoom(1.7, map.width / 2, map.height / 2); Accessible.name: "Zoom in" }
        Btn { width: 44; height: 44; text: "\u2212"; size: 30; onClicked: map.zoom(1 / 1.7, map.width / 2, map.height / 2); Accessible.name: "Zoom out" }
    }
    Text {
        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 5
        text: "\u00a9 OpenStreetMap contributors"
        color: Ui.ink; font.family: Ui.body; font.pixelSize: 11
    }
}
