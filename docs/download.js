"use strict";

// GitHub's /latest omits all pre-releases. This project also ships numbered previews.
function newest(releases) {
    if (!Array.isArray(releases)) return null;
    let best = null;
    for (const release of releases) {
        if (!release || release.draft !== false || !release.published_at || !Array.isArray(release.assets)) continue;
        const parts = /^v(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})$/.exec(release.tag_name);
        if (!parts) continue;
        const version = parts[0].slice(1);
        const rank = +parts[1] * 1e10 + +parts[2] * 1e5 + +parts[3];
        if (best && best.rank >= rank) continue;
        // Read the current owner from the ID-pinned repository's canonical tag.
        const owner = /^https:\/\/github\.com\/([A-Za-z0-9-]{1,39})\//.exec(release.html_url)?.[1];
        if (!owner || /^-|--|-$/.test(owner)) continue;
        const base = "https://github.com/" + owner + "/Qillqay/releases/";
        if (release.html_url !== base + "tag/v" + version) continue;
        for (const name of ["Qillqay-" + version + "-Setup-x64.exe", "Qillqay-" + version + "-windows-x64.zip"]) {
            const url = base + "download/v" + version + "/" + name;
            if (!release.assets.some(a => a && a.state === "uploaded" && a.size > 0 && a.browser_download_url === url)) continue;
            best = {rank, version, url, zip: name.endsWith(".zip")};
            break;
        }
    }
    return best;
}

async function download() {
    const es = /^(es|qu)\b/i.test(navigator.language);
    // Keep existing download links automatic. The repository's website link
    // opens the same page for reading without starting a download.
    const info = location.hash === "#info";
    const status = document.getElementById("status");
    const link = document.getElementById("download");
    document.documentElement.lang = es ? "es" : "en";
    if (es) {
        document.title = "Qillqay · Markdown para Windows";
        const labels = {
            summary: "Escribe notas y guiones en Markdown sin conexión. Para Windows 10 y 11 x64.",
            download: "Descargar desde GitHub",
            notice: "Versión preliminar sin firma digital. Requiere permiso de administrador.",
            news: "Novedades de la 0.28.15",
            marks: "Al pulsar Enter, las palabras que siguen iguales conservan su subrayado sin parpadear.",
            suggest: "Haz clic derecho en una palabra subrayada en quechua para ver hasta cinco sugerencias. Tras descargar el diccionario, la revisión funciona sin conexión.",
            release: "ZIP y sumas SHA-256",
            guide: "Manual",
            fallback: "Todas las versiones"
        };
        for (const [id, text] of Object.entries(labels)) document.getElementById(id).textContent = text;
        const language = document.getElementById("language");
        language.replaceChildren("Elige ", language.querySelector("strong"),
            " para la interfaz y configura el idioma del corrector por separado.");
        document.getElementById("guide").href = "https://github.com/Techpriest776/Qillqay/blob/main/LEEME.txt";
        const screen = document.getElementById("screen");
        screen.href = screen.firstElementChild.src = "visual-es.png?v=lima";
        screen.firstElementChild.alt = "Ampliar el cuaderno de viaje por Lima en Qillqay con el tema Tawantinsuyu Claro";
    }
    status.textContent = es ? "Buscando el instalador…" : "Finding the Windows installer…";
    const cancel = new AbortController();
    const timeout = setTimeout(() => cancel.abort(), 10000);
    try {
        const response = await fetch("https://api.github.com/repositories/1509413978/releases?per_page=20",
            {credentials:"omit", redirect:"error", cache:"no-store", signal:cancel.signal});
        const file = response.ok && newest(await response.json());
        if (!file) throw new Error("No public build");
        status.textContent = info ? "" : (es ? "Si la descarga no empieza, pulsa el botón." : "If the download does not start, use the button above.");
        link.href = file.url;
        link.textContent = (es ? "Descargar" : "Download") + " Qillqay " + file.version + (file.zip ? " (.zip)" : " (.exe)");
        if (!info) window.location.replace(file.url);
    } catch {
        status.textContent = es ? "Abre las versiones de GitHub para descargar Qillqay." : "Open the releases on GitHub to download Qillqay.";
    } finally {
        clearTimeout(timeout);
    }
}
if (typeof document !== "undefined") download();
if (typeof module !== "undefined") module.exports = newest;
