// Run offline with node --test Fuente/descarga.test.js. No external packages.
"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const newest = require("../docs/download.js");

test("the project page only starts downloads through an explicit link", () => {
    for (const search of ["", "?lang=es", "?lang=en", "?download", "?download=0", "?next=download=1"]) {
        assert.equal(newest.directDownload(search), false);
    }
    assert.equal(newest.directDownload("?download=1&lang=es"), true);
    assert.equal(newest.directDownload("?lang=en&download=1"), true);
});

function release(version, formats = ["Setup-x64.exe"], owner = "OriginalOwner") {
    const base = "https://github.com/" + owner + "/Qillqay/releases/";
    return {
        html_url: base + "tag/v" + version,
        tag_name: "v" + version, draft: false, prerelease: true, published_at: "2026-01-01",
        assets: formats.map(format => ({
            state: "uploaded", size: 123,
            browser_download_url: base + "download/v" + version + "/Qillqay-" + version + "-" + format
        }))
    };
}
test("owner renames work, mismatched release and download paths fail closed", () => {
    const before = release("0.27.9"), after = release("0.27.10", undefined, "New-owner2");
    assert.equal(newest([before, after]).url, after.assets[0].browser_download_url);
    assert.equal(newest([{...after, html_url: release("0.27.10").html_url}]), null);
    for (const html_url of [undefined, before.html_url, after.html_url + "/",
        after.html_url.replace("Qillqay", "Other"), after.html_url.replace("github.com", "example.org")])
        assert.equal(newest([{...after, html_url}]), null);
    for (const owner of ["", "other/owner", "x@host", "-x", "x--y", "x-", "x".repeat(40)])
        assert.equal(newest([release("1.2.3", undefined, owner)]), null);
});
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
