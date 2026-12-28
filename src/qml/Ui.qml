pragma Singleton
import QtQuick

// The look, in one place.
QtObject {
    readonly property color paper: "#f7f5ef"
    readonly property color card: "#ffffff"
    readonly property color line: "#e3dfd4"
    readonly property color ink: "#1f2430"
    readonly property color soft: "#6d7280"
    readonly property color accent: "#d9482b"
    readonly property color accentDark: "#b93a20"
    readonly property color good: "#2f8f5b"
    readonly property int radius: 10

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
