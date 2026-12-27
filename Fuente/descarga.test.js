// Run offline with node --test Fuente/descarga.test.js. No external packages.
"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const newest = require("../docs/download.js");

function release(version, formats = ["Setup-x64.exe"]) {
    const base = "https://github.com/Techpriest67/Qillqay/releases/download/v" + version;
    return {
        tag_name: "v" + version, draft: false, prerelease: true, published_at: "2026-01-01",
        assets: formats.map(format => ({
            state: "uploaded", size: 123,
            browser_download_url: base + "/Qillqay-" + version + "-" + format
        }))
    };
}
test("publication changes the destination without changing the link", () => {
    const old = release("0.9.9"), next = release("0.10.0");
    next.draft = true;
    assert.equal(newest([next, old]).version, "0.9.9");
    next.draft = false;
    assert.equal(newest([old, next]).url, next.assets[0].browser_download_url);
    assert.equal(newest([next, old, release("0.11.0", [])]).version, "0.10.0");
});
test("ZIP fallback gives way to the installer as soon as it is uploaded", () => {
    const next = release("1.0.0", ["windows-x64.zip", "Setup-x64.exe"]);
    next.assets[1].state = "pending";
    assert.equal(newest([next]).zip, true);
    next.assets[1].state = "uploaded";
    assert.equal(newest([next]).zip, false);
});
test("ignore malformed versions, unrelated URLs, empty files and unpublished releases", () => {
    const other = release("1.0.0"), empty = release("1.2.0");
    other.assets[0].browser_download_url = "https://example.org/Setup.exe";
    empty.assets[0].size = 0;
    assert.equal(newest([other, empty, {...release("1.1.0"), published_at: null},
        release("1.02.0"), release("1.0.0-rc1"), release("1.2"), {}, null]), null);
    assert.equal(newest({}), null);
});
