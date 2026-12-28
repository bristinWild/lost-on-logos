.pragma library
// Draws a scene (spot-<n>.json) as seen by somebody standing in the street.
//
// World: metres, x east, y north, z up; the player starts at (0, 0). Camera:
// {x, y, yaw, look} with yaw clockwise from north and look = pixels the
// horizon moves for looking up or down (verticals stay vertical).
// Plain painter's algorithm on a 2D canvas: no GPU features are assumed, so it
// draws the same everywhere Basecamp runs.

var EYE = 1.75;
var FAR = 260;
var FOV = 78 * Math.PI / 180;
var REACH = 130;   // how far from the start you may walk

var INK = [29, 37, 96];
var SKIES = [
    { top: [78, 190, 240], low: [189, 239, 252], ground: [111, 212, 79], sun: [-0.5, 0.6], light: 1.0 },
    { top: [120, 170, 246], low: [255, 226, 196], ground: [128, 214, 92], sun: [0.8, 0.3], light: 1.0 },
    { top: [96, 206, 226], low: [214, 246, 240], ground: [96, 204, 110], sun: [0.1, -0.9], light: 0.99 }
];
var WALLS = [[255, 208, 220], [255, 227, 163], [215, 232, 255], [201, 243, 223], [255, 207, 63],
             [255, 178, 150], [226, 214, 255], [255, 244, 222], [160, 222, 240], [255, 190, 110]];
var ROOFS = [[255, 85, 72], [138, 86, 240], [47, 123, 255], [255, 140, 60]];
var AREAS = { water: [75, 188, 240], wood: [70, 184, 100], green: [140, 224, 100], sand: [255, 224, 138],
              farm: [226, 222, 120], pitch: [90, 206, 130], paved: [214, 210, 232] };
var SIGNS = { shop: "#2f7bff", food: "#d63b2f", school: "#7a48dd", health: "#168a4c", civic: "#44508f",
              hotel: "#c2377f", sight: "#a35a1c", transport: "#174fbd", office: "#4a5288",
              worship: "#8b6410", street: "#1f63dd" };

function hash(n) { n = Math.imul(n ^ (n >>> 15), 2246822519); n = Math.imul(n ^ (n >>> 13), 3266489917); return ((n ^ (n >>> 16)) >>> 0) / 4294967296; }
function clamp(v, a, b) { return v < a ? a : v > b ? b : v; }
function hex(s) { return [parseInt(s.substr(1, 2), 16), parseInt(s.substr(3, 2), 16), parseInt(s.substr(5, 2), 16)]; }
function rgb(c) { return "rgb(" + (c[0] | 0) + "," + (c[1] | 0) + "," + (c[2] | 0) + ")"; }
function mixed(a, b, t) { return [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t]; }
function scaled(c, k) { return [Math.min(255, c[0] * k), Math.min(255, c[1] * k), Math.min(255, c[2] * k)]; }

function inRing(p, x, y) {
    var hit = false;
    for (var i = 0, j = p.length - 2; i < p.length; j = i, i += 2)
        if ((p[i + 1] > y) !== (p[j + 1] > y) && x < (p[j] - p[i]) * (y - p[i + 1]) / (p[j + 1] - p[i + 1]) + p[i]) hit = !hit;
    return hit;
}

// Nearest point of segment a-b to (x, y): {x, y, d, t}.
function nearest(ax, ay, bx, by, x, y) {
    var dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy;
    var t = l > 0 ? clamp(((x - ax) * dx + (y - ay) * dy) / l, 0, 1) : 0;
    var px = ax + dx * t, py = ay + dy * t;
    return { x: px, y: py, d: Math.hypot(px - x, py - y), t: t };
}

// Work done once per scene.
function prepare(scene) {
    var m = { sky: SKIES[scene.seed % SKIES.length], seed: scene.seed, yaw: scene.yaw, areas: scene.areas.slice(),
              lines: scene.lines, roads: scene.roads.slice(), walls: [], trees: [], signs: [], rings: [] };
    m.roads.sort(function (a, b) { return a.w - b.w; }); // big roads over small ones
    var rank = { farm: 0, green: 1, wood: 2, sand: 3, paved: 4, pitch: 5, water: 6 };
    m.areas.sort(function (a, b) { return rank[a.k] - rank[b.k]; });

    scene.buildings.forEach(function (b) {
        var p = b.p, area = 0, i, n = p.length;
        for (i = 0; i + 3 < n; i += 2) area += p[i] * p[i + 3] - p[i + 2] * p[i + 1];
        if (Math.abs(area) < 4) return;
        if (area < 0) { var q = []; for (i = n - 2; i >= 0; i -= 2) q.push(p[i], p[i + 1]); p = q; } // counter-clockwise
        m.rings.push(p);
        var wall = b.c ? hex(b.c) : WALLS[b.s % WALLS.length], roof = null, cx = 0, cy = 0;
        if (b.r && n <= 20) {
            for (i = 0; i < n - 2; i += 2) { cx += p[i] / (n / 2 - 1); cy += p[i + 1] / (n / 2 - 1); }
            roof = { x: cx, y: cy, z: b.h + clamp(Math.sqrt(Math.abs(area)) * 0.16, 1.2, 5), c: ROOFS[b.s % ROOFS.length] };
        }
        for (i = 0; i + 3 < n; i += 2) {
            var ax = p[i], ay = p[i + 1], bx = p[i + 2], by = p[i + 3], len = Math.hypot(bx - ax, by - ay);
            if (len < 0.2) continue;
            var parts = Math.max(1, Math.ceil(len / 12)); // short pieces sort better
            for (var k = 0; k < parts; ++k)
                m.walls.push({ ax: ax + (bx - ax) * k / parts, ay: ay + (by - ay) * k / parts,
                               bx: ax + (bx - ax) * (k + 1) / parts, by: ay + (by - ay) * (k + 1) / parts,
                               nx: (by - ay) / len, ny: -(bx - ax) / len, len: len / parts, h: b.h, c: wall,
                               s: b.s + k, roof: roof, door: k === 0, from: k === 0, to: k === parts - 1 });
        }
    });

    for (var t = 0; t + 1 < scene.trees.length; t += 2) m.trees.push({ x: scene.trees[t], y: scene.trees[t + 1] });
    // Woods and parks are mapped as areas: plant them.
    m.areas.forEach(function (a, ai) {
        if ((a.k !== "wood" && a.k !== "green") || m.trees.length > 900) return;
        var step = a.k === "wood" ? 8 : 19, x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
        for (var i = 0; i < a.p.length; i += 2) {
            x0 = Math.min(x0, a.p[i]); x1 = Math.max(x1, a.p[i]); y0 = Math.min(y0, a.p[i + 1]); y1 = Math.max(y1, a.p[i + 1]);
        }
        x0 = Math.max(x0, -150); x1 = Math.min(x1, 150); y0 = Math.max(y0, -150); y1 = Math.min(y1, 150);
        for (var gx = Math.ceil(x0 / step); gx * step < x1; ++gx)
            for (var gy = Math.ceil(y0 / step); gy * step < y1 && m.trees.length < 900; ++gy) {
                var h = gx * 7919 + gy * 104729 + ai;
                var x = (gx + hash(h) - 0.5) * step, y = (gy + hash(h + 1) - 0.5) * step;
                if (inRing(a.p, x, y) && roadGap(m, x, y) > 2 && !insideAny(m, x, y)) m.trees.push({ x: x, y: y });
            }
    });
    m.trees.forEach(function (o, i) { o.h = 5 + 5 * hash(i * 31 + m.seed); o.s = hash(i * 17 + 5); });

    scene.signs.forEach(function (s) { placeSign(m, s); });
    return m;
}

function insideAny(m, x, y) {
    for (var i = 0; i < m.rings.length; ++i) if (inRing(m.rings[i], x, y)) return true;
    return false;
}

// Metres from the edge of the nearest road.
function roadGap(m, x, y) {
    var best = 1e9;
    for (var r = 0; r < m.roads.length; ++r) {
        var p = m.roads[r].p;
        for (var i = 0; i + 3 < p.length; i += 2) best = Math.min(best, nearest(p[i], p[i + 1], p[i + 2], p[i + 3], x, y).d - m.roads[r].w / 2);
    }
    return best;
}

// A sign hangs on the closest wall that faces a road; with no wall it stands on
// a pole.
function placeSign(m, s) {
    var o = { t: s.t || (s.k === "worship" ? "place of worship" : ""), c: SIGNS[s.k] || SIGNS.office, k: s.k, x: s.x, y: s.y, z: 2.7, pole: true };
    if (!o.t) return;
    if (o.t.length > 34) o.t = o.t.substr(0, 33) + "\u2026";
    if (s.k !== "street" && s.k !== "transport") {
        var best = null, score = 1e9;
        for (var i = 0; i < m.walls.length; ++i) {
            var w = m.walls[i];
            if (w.len < 1.5) continue;
            var n = nearest(w.ax, w.ay, w.bx, w.by, s.x, s.y);
            if (n.d > 22 || n.d > score) continue;
            var v = n.d + 0.8 * clamp(roadGap(m, n.x + w.nx, n.y + w.ny), 0, 40);
            if (v < score) { score = v; best = { w: w, n: n }; }
        }
        if (best) {
            var u = clamp(best.n.t, 0.2, 0.8);
            o.x = best.w.ax + (best.w.bx - best.w.ax) * u + best.w.nx * 0.4;
            o.y = best.w.ay + (best.w.by - best.w.ay) * u + best.w.ny * 0.4;
            o.nx = best.w.nx; o.ny = best.w.ny; o.pole = false; o.z = 3.2;
        }
    }
    for (var k = 0; k < m.signs.length; ++k)
        if (Math.hypot(m.signs[k].x - o.x, m.signs[k].y - o.y) < 3 && Math.abs(m.signs[k].z - o.z) < 0.8) { o.z += 0.95; k = -1; if (o.z > 9) return; }
    m.signs.push(o);
}

// Where walking `metres` ahead gets you: the nearest walkable road point, or
// null if there is none that way.
function walk(m, cam, metres) {
    var tx = cam.x + Math.sin(cam.yaw) * metres, ty = cam.y + Math.cos(cam.yaw) * metres, best = null;
    m.roads.forEach(function (r) {
        if (!r.walk) return;
        for (var i = 0; i + 3 < r.p.length; i += 2) {
            var n = nearest(r.p[i], r.p[i + 1], r.p[i + 2], r.p[i + 3], tx, ty);
            if (!best || n.d < best.d) best = n;
        }
    });
    if (!best || best.d > Math.abs(metres) * 0.8 || Math.hypot(best.x, best.y) > REACH) return null;
    if (Math.hypot(best.x - cam.x, best.y - cam.y) < Math.abs(metres) * 0.35 || insideAny(m, best.x, best.y)) return null;
    return best;
}

function render(ctx, W, H, m, cam) {
    var f = W / 2 / Math.tan(FOV / 2), horizon = H * 0.54 + cam.look, sn = Math.sin(cam.yaw), cs = Math.cos(cam.yaw), i;
    var side = Math.tan(FOV / 2) * 1.15;

    // to camera space: right, depth
    function right(x, y) { return (x - cam.x) * cs - (y - cam.y) * sn; }
    function depth(x, y) { return (x - cam.x) * sn + (y - cam.y) * cs; }
    function fog(c, d) { return rgb(mixed(c, m.sky.low, clamp((d - 40) / (FAR - 40), 0, 1) * 0.85)); }

    var grad = ctx.createLinearGradient(0, horizon - H * 0.9, 0, horizon);
    grad.addColorStop(0, rgb(m.sky.top)); grad.addColorStop(1, rgb(m.sky.low));
    ctx.fillStyle = grad; ctx.fillRect(0, 0, W, Math.max(0, horizon + 1));
    clouds(ctx, W, horizon, m, cam, f);
    var floor = ctx.createLinearGradient(0, horizon, 0, horizon + H * 0.13);
    floor.addColorStop(0, rgb(mixed(m.sky.ground, m.sky.low, 0.6))); floor.addColorStop(1, rgb(m.sky.ground));
    ctx.fillStyle = floor; ctx.fillRect(0, horizon, W, Math.max(0, H - horizon));

    // Flat things: clip to what is in front, project, fill.
    var NEAR = 0.25, poly = [], out = [];
    function ground(xy, colour) {
        poly.length = 0; out.length = 0;
        var k, close = 1e9, front = false;
        for (k = 0; k + 1 < xy.length; k += 2) {
            var d = depth(xy[k], xy[k + 1]);
            poly.push(right(xy[k], xy[k + 1]), d);
            if (d > NEAR) front = true;
            if (d < close) close = d;
        }
        if (!front || close > FAR) return;
        for (k = 0; k < poly.length; k += 2) {
            var q = (k + 2) % poly.length, d1 = poly[k + 1], d2 = poly[q + 1];
            if (d1 > NEAR) out.push(poly[k], d1);
            if ((d1 > NEAR) !== (d2 > NEAR)) { var t = (NEAR - d1) / (d2 - d1); out.push(poly[k] + (poly[q] - poly[k]) * t, NEAR); }
        }
        if (out.length < 6) return;
        ctx.beginPath();
        for (k = 0; k < out.length; k += 2) {
            var sx = W / 2 + out[k] * f / out[k + 1], sy = horizon + EYE * f / out[k + 1];
            if (k) ctx.lineTo(sx, sy); else ctx.moveTo(sx, sy);
        }
        ctx.closePath(); ctx.fillStyle = colour; ctx.fill();
    }
    function ribbon(p, width, colour, joints) {
        for (var k = 0; k + 3 < p.length; k += 2) {
            var ax = p[k], ay = p[k + 1], bx = p[k + 2], by = p[k + 3], l = Math.hypot(bx - ax, by - ay);
            if (l < 0.05) continue;
            var d = nearest(ax, ay, bx, by, cam.x, cam.y).d;
            if (d > FAR) continue;
            var ox = (by - ay) / l * width / 2, oy = -(bx - ax) / l * width / 2;
            // Long pieces are cut so distant parts fade on their own.
            var parts = Math.max(1, Math.ceil(l / 60));
            for (var s = 0; s < parts; ++s) {
                var x1 = ax + (bx - ax) * s / parts, y1 = ay + (by - ay) * s / parts, x2 = ax + (bx - ax) * (s + 1) / parts, y2 = ay + (by - ay) * (s + 1) / parts;
                ground([x1 + ox, y1 + oy, x2 + ox, y2 + oy, x2 - ox, y2 - oy, x1 - ox, y1 - oy], fog(colour, nearest(x1, y1, x2, y2, cam.x, cam.y).d));
            }
            if (joints && d < 90) {
                var c = [];
                for (var a = 0; a < 8; ++a) c.push(bx + Math.cos(a * Math.PI / 4) * width / 2, by + Math.sin(a * Math.PI / 4) * width / 2);
                ground(c, fog(colour, Math.hypot(bx - cam.x, by - cam.y)));
            }
        }
    }
    m.areas.forEach(function (a) { ground(a.p, rgb(mixed(AREAS[a.k] || AREAS.paved, m.sky.low, 0.12))); });
    m.lines.forEach(function (l) { if (l.k === "water") ribbon(l.p, l.w, AREAS.water, true); });
    m.roads.forEach(function (r) { if (r.w >= 5 && r.k !== "motorway") ribbon(r.p, r.w + 3.4, [233, 228, 245], true); });
    m.roads.forEach(function (r) {
        ribbon(r.p, r.w, r.k === "path" ? [240, 206, 140] : r.k === "pedestrian" ? [246, 224, 200] : [91, 99, 146], true);
    });
    m.roads.forEach(function (r) {
        if (r.w < 7.5 || r.k === "pedestrian") return;
        for (var k = 0; k + 3 < r.p.length; k += 2) { // dashes down the middle
            var ax = r.p[k], ay = r.p[k + 1], l = Math.hypot(r.p[k + 2] - ax, r.p[k + 3] - ay), ux = (r.p[k + 2] - ax) / l, uy = (r.p[k + 3] - ay) / l;
            for (var q = 1.5; q + 2 < l; q += 6) {
                var x = ax + ux * q, y = ay + uy * q;
                if (Math.hypot(x - cam.x, y - cam.y) < 70) ribbon([x, y, x + ux * 2.4, y + uy * 2.4], 0.2, [255, 226, 122], false);
            }
        }
    });
    m.lines.forEach(function (l) {
        if (l.k !== "rail") return;
        ribbon(l.p, 2.8, [176, 130, 100], false);
        [-0.72, 0.72].forEach(function (o) {
            for (var k = 0; k + 3 < l.p.length; k += 2) {
                var dx = l.p[k + 2] - l.p[k], dy = l.p[k + 3] - l.p[k + 1], n = Math.hypot(dx, dy) || 1;
                ribbon([l.p[k] + dy / n * o, l.p[k + 1] - dx / n * o, l.p[k + 2] + dy / n * o, l.p[k + 3] - dx / n * o], 0.14, [60, 66, 120], false);
            }
        });
    });

    // Standing things, far to near.
    var todo = [];
    for (i = 0; i < m.walls.length; ++i) {
        var w = m.walls[i];
        if ((cam.x - w.ax) * w.nx + (cam.y - w.ay) * w.ny <= 0) continue;
        var dist = Math.hypot((w.ax + w.bx) / 2 - cam.x, (w.ay + w.by) / 2 - cam.y);
        if (dist > FAR) continue;
        var da = depth(w.ax, w.ay), db = depth(w.bx, w.by), ra = right(w.ax, w.ay), rb = right(w.bx, w.by);
        if (da < NEAR && db < NEAR) continue;
        if ((ra > Math.max(da, 0) * side + 1 && rb > Math.max(db, 0) * side + 1) ||
            (ra < -Math.max(da, 0) * side - 1 && rb < -Math.max(db, 0) * side - 1)) continue;
        todo.push({ d: dist, w: w });
    }
    function visible(o, reach) {
        var d = depth(o.x, o.y);
        return d > 0.8 && d < reach && Math.abs(right(o.x, o.y)) < d * side + 4;
    }
    for (i = 0; i < m.trees.length; ++i)
        if (visible(m.trees[i], 170)) todo.push({ d: Math.hypot(m.trees[i].x - cam.x, m.trees[i].y - cam.y), t: m.trees[i] });
    for (i = 0; i < m.signs.length; ++i) {
        var g = m.signs[i];
        if (g.nx !== undefined && (cam.x - g.x) * g.nx + (cam.y - g.y) * g.ny <= 0) continue;
        // Drawn just after the wall it hangs on.
        if (visible(g, 130)) todo.push({ d: Math.hypot(g.x - cam.x, g.y - cam.y) - (g.pole ? 0 : 6), g: g });
    }
    todo.sort(function (a, b) { return b.d - a.d; });
    for (i = 0; i < todo.length; ++i) {
        if (todo[i].w) wall(todo[i].w, todo[i].d);
        else if (todo[i].t) tree(todo[i].t);
        else sign(todo[i].g);
    }

    function wall(w, d) {
        var r1 = right(w.ax, w.ay), d1 = depth(w.ax, w.ay), r2 = right(w.bx, w.by), d2 = depth(w.bx, w.by), u1 = 0, u2 = 1, t;
        var full1 = d1, full2 = d2, fr1 = r1, fr2 = r2;
        if (d1 < NEAR) { t = (NEAR - d1) / (d2 - d1); r1 += (r2 - r1) * t; d1 = NEAR; u1 = t; }
        else if (d2 < NEAR) { t = (NEAR - d2) / (d1 - d2); r2 += (r1 - r2) * t; d2 = NEAR; u2 = 1 - t; }
        var lit = m.sky.light * (0.9 + 0.1 * clamp(w.nx * m.sky.sun[0] + w.ny * m.sky.sun[1], -1, 1));
        var x1 = W / 2 + r1 * f / d1, x2 = W / 2 + r2 * f / d2, s1 = f / d1, s2 = f / d2;
        if (w.roof) {
            var rd = depth(w.roof.x, w.roof.y);
            if (rd > NEAR) face([x1, horizon - (w.h - EYE) * s1, x2, horizon - (w.h - EYE) * s2,
                                 W / 2 + right(w.roof.x, w.roof.y) * f / rd, horizon - (w.roof.z - EYE) * f / rd], fog(scaled(w.roof.c, lit), d), w.from && w.to ? pen(d) : 0);
        }
        face([x1, horizon + EYE * s1, x2, horizon + EYE * s2, x2, horizon - (w.h - EYE) * s2, x1, horizon - (w.h - EYE) * s1], fog(scaled(w.c, lit), d));
        var line = pen(d);
        if (line > 0.5) {
            var top1 = horizon - (w.h - EYE) * s1, top2 = horizon - (w.h - EYE) * s2, low1 = horizon + EYE * s1, low2 = horizon + EYE * s2;
            ctx.strokeStyle = fog(INK, d); ctx.lineWidth = line; ctx.lineCap = "round";
            ctx.beginPath(); ctx.moveTo(x1, top1); ctx.lineTo(x2, top2); ctx.moveTo(x1, low1); ctx.lineTo(x2, low2);
            if (w.from && u1 === 0) { ctx.moveTo(x1, top1); ctx.lineTo(x1, low1); }
            if (w.to && u2 === 1) { ctx.moveTo(x2, top2); ctx.lineTo(x2, low2); }
            ctx.stroke();
        }
        if (d > 95 || Math.abs(x2 - x1) < 9 || w.h < 3) return;

        var floors = Math.min(40, Math.max(1, Math.floor((w.h - 0.4) / 3.05))), across = Math.floor(w.len / 2.7);
        if (across < 1) return;
        var glass = fog([176, 236, 255], d), shut = fog(mixed([138, 75, 50], w.c, 0.1), d);
        for (var a = 0; a < across; ++a) {
            var c = (a + 0.5) / across, hw = 0.6 / w.len, ua = c - hw, ub = c + hw;
            if (ua < u1 + 0.001 || ub > u2 - 0.001) continue;
            var za = full1 + (full2 - full1) * ua, zb = full1 + (full2 - full1) * ub;
            var xa = W / 2 + (fr1 + (fr2 - fr1) * ua) * f / za, xb = W / 2 + (fr1 + (fr2 - fr1) * ub) * f / zb;
            if (Math.max(xa, xb) < 0 || Math.min(xa, xb) > W) continue;
            var door = w.door && a === (w.s % across);
            for (var l = 0; l < floors; ++l) {
                var z0 = l * 3.05 + (l === 0 && door ? 0 : 1.0), z1 = l * 3.05 + (l === 0 && door ? 2.15 : 2.45);
                if (z1 > w.h - 0.2) break;
                face([xa, horizon - (z0 - EYE) * f / za, xb, horizon - (z0 - EYE) * f / zb, xb, horizon - (z1 - EYE) * f / zb, xa, horizon - (z1 - EYE) * f / za],
                     l === 0 && door ? shut : glass, pen(d) * 0.7);
                if (d < 45 && !(l === 0 && door)) { // a sill
                    var h0 = f / za, h1 = f / zb;
                    face([xa - 0.12 * h0, horizon - (z0 - EYE) * h0, xb + 0.12 * h1, horizon - (z0 - EYE) * h1, xb + 0.12 * h1, horizon - (z0 - 0.18 - EYE) * h1, xa - 0.12 * h0, horizon - (z0 - 0.18 - EYE) * h0],
                         fog(ROOFS[w.s % ROOFS.length], d), pen(d) * 0.6);
                }
            }
        }
    }
    // How thick the outline is at this distance.
    function pen(d) { return clamp(46 / d, 0, 3.4) * W / 1200; }
    function face(p, colour, line) {
        ctx.beginPath(); ctx.moveTo(p[0], p[1]);
        for (var k = 2; k < p.length; k += 2) ctx.lineTo(p[k], p[k + 1]);
        ctx.closePath(); ctx.fillStyle = colour; ctx.fill();
        ctx.lineJoin = "round";
        if (line > 0.5) { ctx.strokeStyle = rgb(INK); ctx.lineWidth = line; }
        else { ctx.strokeStyle = colour; ctx.lineWidth = 0.6; } // closes hairline gaps
        ctx.stroke();
    }
    function tree(o) {
        var d = depth(o.x, o.y), s = f / d, x = W / 2 + right(o.x, o.y) * s, base = horizon + EYE * s, line = pen(d);
        var leaf = mixed([55, 184, 99], [110, 206, 74], o.s), r = o.h * 0.26 * s, y = base - o.h * 0.68 * s, w = 0.17 * s, ink = fog(INK, d);
        if (line > 0.5) {
            ctx.fillStyle = ink; ctx.fillRect(x - w - line, y, (w + line) * 2, base - y + line);
            disc(x - r * 0.62, y + r * 0.3, r * 0.74 + line); disc(x + r * 0.62, y + r * 0.26, r * 0.72 + line); disc(x, y - r * 0.32, r + line);
        }
        ctx.fillStyle = fog([168, 100, 60], d); ctx.fillRect(x - w, y, w * 2, base - y);
        ctx.fillStyle = fog(scaled(leaf, 0.8), d); disc(x - r * 0.62, y + r * 0.3, r * 0.74); disc(x + r * 0.62, y + r * 0.26, r * 0.72); disc(x, y - r * 0.32, r);
        ctx.fillStyle = fog(leaf, d); disc(x - r * 0.12, y - r * 0.42, r * 0.84); disc(x - r * 0.68, y + r * 0.2, r * 0.56);
        if (d < 60) { ctx.fillStyle = "rgba(255,255,255,0.6)"; disc(x - r * 0.42, y - r * 0.78, r * 0.13); }
    }
    function disc(x, y, r) { ctx.beginPath(); ctx.arc(x, y, r, 0, Math.PI * 2, false); ctx.fill(); }
    function sign(o) {
        var d = depth(o.x, o.y), s = f / d, px = clamp((o.k === "street" ? 0.36 : 0.5) * s, 0, 28);
        if (px < 2.5) return;
        var x = W / 2 + right(o.x, o.y) * s, y = horizon - (o.z - EYE) * s;
        ctx.font = "bold " + Math.max(7, Math.round(px)) + "px Nunito, sans-serif";
        var small = px < 7, tw = small ? o.t.length * px * 0.55 : ctx.measureText(o.t).width, bw = tw + px * 1.1, bh = px * 1.7;
        var line = small ? 0 : Math.max(1.5, px * 0.16), foot = horizon + EYE * s;
        if (o.pole) {
            var half = Math.max(0.8, 0.06 * s);
            if (line) { ctx.fillStyle = rgb(INK); ctx.fillRect(x - half - line * 0.7, y, (half + line * 0.7) * 2, foot - y); }
            ctx.fillStyle = fog([201, 138, 82], d); ctx.fillRect(x - half, y, half * 2, foot - y);
        }
        if (small) { ctx.fillStyle = fog(hex(o.c), d); ctx.fillRect(x - bw / 2, y - bh / 2, bw, bh); return; }
        var round = Math.min(9, bh * 0.28);
        ctx.lineJoin = "round"; ctx.strokeStyle = rgb(INK); ctx.lineWidth = line * 2; ctx.fillStyle = rgb(INK);
        ctx.beginPath(); ctx.roundedRect(x - bw / 2, y - bh / 2, bw, bh + px * 0.18, round, round); ctx.stroke(); ctx.fill();
        ctx.beginPath(); ctx.roundedRect(x - bw / 2, y - bh / 2, bw, bh, round, round); ctx.fillStyle = o.c; ctx.fill();
        ctx.fillStyle = "#ffffff"; ctx.textAlign = "center"; ctx.textBaseline = "middle"; ctx.fillText(o.t, x, y);
    }
}

// Puffy clouds and a sun that stay where they are as you turn.
function clouds(ctx, W, horizon, m, cam, f) {
    function across(a) {
        a = Math.atan2(Math.sin(a - cam.yaw), Math.cos(a - cam.yaw));
        return Math.abs(a) > 1 ? null : W / 2 + Math.tan(a) * f;
    }
    function dots(list, grow) {
        ctx.beginPath();
        list.forEach(function (c) { ctx.moveTo(c[0] + c[2] + grow, c[1]); ctx.arc(c[0], c[1], c[2] + grow, 0, Math.PI * 2, false); });
        ctx.fill();
    }
    var line = 3 * W / 1200, sx = across(Math.atan2(m.sky.sun[0], m.sky.sun[1])), sy = horizon - 0.44 * f;
    if (sx !== null) {
        ctx.fillStyle = rgb(INK); dots([[sx, sy, f * 0.062]], line);
        ctx.fillStyle = "#ffd84a"; dots([[sx, sy, f * 0.062]], 0);
        ctx.fillStyle = "#fff0a8"; dots([[sx - f * 0.02, sy - f * 0.02, f * 0.018]], 0);
    }
    for (var i = 0; i < 9; ++i) {
        var x = across(i * Math.PI * 2 / 9 + hash(m.seed + i * 11) * 0.5), y = horizon - (0.26 + 0.3 * hash(m.seed + i * 7)) * f, s = f * (0.03 + 0.03 * hash(m.seed + i));
        if (x === null) continue;
        var puffs = [[x - s * 1.5, y, s * 0.75], [x - s * 0.5, y - s * 0.5, s * 1.1], [x + s * 0.75, y - s * 0.2, s * 0.9], [x + s * 1.7, y + s * 0.1, s * 0.6]];
        ctx.fillStyle = rgb(INK); dots(puffs, line); ctx.fillRect(x - s * 1.5, y, s * 3.2, s * 0.75 + line);
        ctx.fillStyle = "#ffffff"; dots(puffs, 0); ctx.fillRect(x - s * 1.5, y, s * 3.2, s * 0.72);
    }
}
