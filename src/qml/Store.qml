import QtQuick

// The backend's state as plain objects, and one way to call it.
QtObject {
    id: store
    property var backend: null
    property string message: ""

    function parse(text, other) { try { return JSON.parse(text); } catch (e) { return other; } }
    readonly property var packs: backend ? parse(backend.packsJson, []) : []
    readonly property var regions: backend ? parse(backend.regionsJson, []) : []
    readonly property string regionsState: backend ? backend.regionsState : ""
    property var job: ({})
    readonly property string jobText: backend ? backend.jobJson : "{}"
    onJobTextChanged: job = parse(jobText, {})

    function fail(text) { message = String(text); }
    // Slots that answer "" or an error message.
    function call(pending, ok) {
        logos.watch(pending, function (e) { if (e) store.fail(e); else if (ok) ok(); }, function (e) { store.fail(e); });
    }
    // Slots that answer JSON, with "error" when they failed.
    function json(pending, ok, failed) {
        logos.watch(pending, function (text) {
            var r = store.parse(text, { error: "Unexpected reply." });
            if (r.error) failed(r.error); else ok(r);
        }, function (e) { failed(String(e)); });
    }
}
