import { resolve } from "node:path";

// Loads the built module and the real osm module in the Logos host:
// nix build .#integration-test -L
// There is no network in the build, so this covers loading and the calls
// between the two modules; scripts/test-app.sh covers playing.
const root = process.env.LOGOS_QT_MCP;
if (!root) throw new Error("run through `nix build .#integration-test -L`");
const { test, run } = await import(resolve(root, "test-framework/framework.mjs"));

test("the maps screen opens", async (app) => {
    await app.waitFor(async () => { await app.expectTexts(["Lost on\nLogos", "Get your first map"]); },
                      { timeout: 60000, interval: 500, description: "the first screen" });
});

test("the osm module answers with its regions", async (app) => {
    await app.waitFor(async () => { await app.expectTexts(["With real photos", "Without photos", "Argentina", "Get"]); },
                      { timeout: 90000, interval: 500, description: "the region list" });
});

run();
