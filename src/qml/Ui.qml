pragma Singleton
import QtQuick

// The look, in one place: toys with a thick outline.
QtObject {
    readonly property color ink: "#1d2560"
    readonly property color sky: "#a5e6ff"
    readonly property color sea: "#4bbcf0"
    readonly property color paper: "#dfeaff"
    readonly property color card: "#ffffff"
    readonly property color line: "#c5cbe6"
    readonly property color soft: "#4a5288"
    readonly property color sun: "#ffcf3f"
    readonly property color mint: "#c9f3df"
    readonly property color grass: "#6fd44f"
    readonly property color sand: "#ffe08a"
    readonly property color red: "#ff5548"
    readonly property color good: "#22a869"
    readonly property color pencil: "#2f5fd0"
    readonly property color road: "#5b6392"

    // Lilita One for names and numbers, Nunito for reading. Both SIL OFL 1.1.
    readonly property FontLoader bigFont: FontLoader { source: "fonts/LilitaOne-Regular.ttf" }
    readonly property FontLoader textFont: FontLoader { source: "fonts/Nunito-Bold.ttf" }
    readonly property string big: bigFont.name
    readonly property string body: textFont.name

    // A map's picture. Maps made from a file share one.
    function tile(id) { return "art/map-" + (/^file_/.test(id) ? "file" : String(id).replace(/[^a-z0-9]/g, "_")) + ".png"; }

    function thousands(n) {
        var t = String(Math.round(n)), out = "";
        for (var i = 0; i < t.length; ++i) out += (i && (t.length - i) % 3 === 0 ? "," : "") + t[i];
        return out;
    }
    function distance(m) {
        if (m < 1000) return Math.round(m) + " m";
        return m < 10000 ? (m / 1000).toFixed(1) + " km" : thousands(m / 1000) + " km";
    }
    function size(b) { return b >= 1e9 ? (b / 1e9).toFixed(1) + " GB" : Math.max(1, Math.round(b / 1e6)) + " MB"; }
    function licence(l) {
        return ({ "CC-BY-SA-4.0": "CC BY-SA 4.0", "CC-BY-4.0": "CC BY 4.0", "CC0-1.0": "CC0", "etalab-2.0": "Licence Ouverte 2.0" })[l] || l || "";
    }
    function date(v) { return /^\d{8}$/.test(v || "") ? v.substr(0, 4) + "-" + v.substr(4, 2) + "-" + v.substr(6, 2) : (v || ""); }
}
