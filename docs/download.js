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

// The landing page and shared section links never trigger a download.
function directDownload(search) {
    return new URLSearchParams(search).get("download") === "1";
}

async function latest() {
    const cancel = new AbortController();
    const timeout = setTimeout(() => cancel.abort(), 10000);
    try {
        const response = await fetch("https://api.github.com/repositories/1509413978/releases?per_page=20",
            {credentials:"omit", redirect:"error", cache:"no-store", signal:cancel.signal});
        return response.ok ? newest(await response.json()) : null;
    } catch {
        return null;
    } finally {
        clearTimeout(timeout);
    }
}

function scriptDemo(section) {
    const scene = section.querySelector("#scene");
    const picker = section.querySelector(".script-views");
    const source = scene.querySelector("pre");

    function update() {
        const file = ["<!-- qillqay:guion -->"];
        for (const row of scene.querySelectorAll("[data-md]")) {
            if (row.matches(".slug, .speaker")) file.push("");
            file.push(row.dataset.md + row.textContent);
        }
        source.textContent = file.join("\n");
    }

    for (const button of picker.children) {
        button.onclick = () => {
            for (const tab of picker.children) tab.setAttribute("aria-pressed", String(tab === button));
            scene.classList.toggle("raw", button === picker.lastElementChild);
        };
    }
    picker.hidden = false;
    return update;
}

function linkDemo(demo) {
    const back = demo.querySelector("#back-to-plan");
    const file = demo.querySelector("#link-file");
    const plan = demo.querySelector("#plan");
    let origin = null;

    function show(link) {
        origin = link;
        const page = link ? document.getElementById(link.getAttribute("aria-controls")) : plan;
        for (const item of plan.parentElement.children) item.inert = item !== page;
        back.hidden = !link;
        const path = page.querySelector("code")?.textContent || "";
        file.textContent = path.split("#")[0].split("/").pop() || "Plan.md";
    }

    for (const link of plan.querySelectorAll("button")) {
        link.onclick = () => {
            show(link);
            back.focus();
        };
    }
    back.onclick = () => {
        const previous = origin;
        show(null);
        previous.focus();
    };
    return open => show(open ? origin : null);
}

function init() {
    const byId = id => document.getElementById(id);
    const params = new URLSearchParams(location.search);
    const picker = byId("lang");
    const menu = byId("menu");
    const nav = byId("nav");
    const themes = document.querySelectorAll("[data-theme]");
    const views = document.querySelectorAll("[data-view]");
    const text = [...document.querySelectorAll("[data-en]")].map(el => [el, el.textContent]);
    const title = document.title;
    const updateScript = scriptDemo(byId("script-mode"));
    const updateLinks = linkDemo(byId("link-demo"));
    const jump = directDownload(location.search);
    let lang = params.get("lang");
    if (lang !== "es" && lang !== "en") lang = /^(es|qu)\b/i.test(navigator.language) ? "es" : "en";
    let es, message = "", activeView = params.get("view") === "links" ? document.querySelector('[data-view="links"]') : views[0];

    function toggleMenu(open) {
        nav.classList.toggle("open", open);
        menu.setAttribute("aria-expanded", String(open));
    }

    function updateImage(id, path, alt) {
        const img = byId(id);
        if (img.getAttribute("src") !== path) img.src = path;
        img.alt = alt;
    }

    function showTheme(button) {
        const theme = button.dataset.theme;
        for (const option of themes) {
            if (option.dataset.theme === "visual") option.ariaLabel = es ? "Tawantinsuyu Oscuro" : "Tawantinsuyu Dark";
            if (option.dataset.theme === "qillqay-claro") option.ariaLabel = es ? "Tawantinsuyu Claro" : "Tawantinsuyu Light";
            option.title = option.ariaLabel;
            option.setAttribute("aria-pressed", String(button === option));
        }
        byId("selected").textContent = button.ariaLabel;
        const path = (theme === "visual" ? "" : "views/") + theme + "-" + lang + ".png";
        updateImage("screen", path, (es ? "Cuaderno de viaje por Lima en " : "Lima travel journal in ") + button.ariaLabel);
    }

    function showView(button, expand = true) {
        activeView = button;
        for (const option of views) {
            option.setAttribute("aria-expanded", String(expand && button === option));
            byId(option.getAttribute("aria-controls")).hidden = !expand || button !== option;
        }
        const links = button.dataset.view === "links";
        const open = links && expand;
        byId("link-demo").hidden = !open;
        byId("example").hidden = open;
        updateLinks(open);
        if (open) return;

        const mode = links ? "split" : button.dataset.view;
        const path = (mode === "visual" ? "" : "views/") + mode + "-" + lang + ".png";
        const descriptions = es ? {
            split: "El cuaderno de viaje en dos paneles",
            visual: "Tabla de paradas y lista de tareas del cuaderno de viaje"
        } : {
            split: "The travel journal in two panes",
            visual: "Route table and checklist in the travel journal"
        };
        updateImage("example", path, descriptions[mode]);
    }

    function updateStatus() {
        const messages = {
            fallback: es ? "No se pudo consultar GitHub. Puedes descargar la versión indicada." :
                "Couldn’t check GitHub. You can still download the version shown.",
            download: es ? "Si la descarga no empieza, pulsa el botón de descarga." :
                "If the download doesn’t start, use the download button."
        };
        byId("status").textContent = messages[message] || "";
    }

    function localize() {
        es = lang === "es";
        document.documentElement.lang = picker.value = lang;
        document.title = es ? title : "Qillqay · Markdown editor for Windows";
        for (const [el, original] of text) el.textContent = es ? original : el.dataset.en;
        for (const a of document.querySelectorAll(".guide")) {
            a.href = "https://github.com/Techpriest776/Qillqay/blob/main/" + (es ? "LEEME.txt" : "MANUAL.md");
        }
        updateScript();
        updateImage("export-preview", "views/export-" + lang + ".png", es ?
            "Lima frente al mar, tabla y lista de tareas en el HTML exportado" :
            "Lima by the Sea, with a table and checklist in the exported HTML");
        showTheme(document.querySelector("[data-theme][aria-pressed=true]"));
        showView(activeView, activeView.getAttribute("aria-expanded") === "true");
        updateStatus();
    }

    picker.onchange = () => {
        lang = picker.value;
        const url = new URL(location.href);
        url.searchParams.set("lang", lang);
        url.searchParams.delete("download");
        history.replaceState(null, "", url);
        localize();
    };
    menu.onclick = () => {
        const open = !nav.classList.contains("open");
        toggleMenu(open);
        if (open) [...nav.querySelectorAll("a")].find(a => a.offsetWidth)?.focus();
    };
    document.addEventListener("keydown", event => {
        if (event.key === "Escape" && nav.classList.contains("open")) {
            toggleMenu(false);
            menu.focus();
        }
    });
    document.addEventListener("click", event => {
        if (!menu.contains(event.target)) toggleMenu(false);
    });
    document.addEventListener("focusin", event => {
        if (!nav.contains(event.target) && event.target !== menu) toggleMenu(false);
    });
    for (const button of themes) button.onclick = () => showTheme(button);
    for (const button of views) button.onclick = () => showView(button, button.getAttribute("aria-expanded") !== "true");
    localize();
    document.documentElement.classList.add("ready");
    menu.hidden = picker.parentElement.hidden = document.querySelector("#themes figcaption").hidden = false;

    // Static links remain usable with JavaScript disabled or when GitHub rate-limits the API.
    const link = byId("download");
    if (jump) {
        params.delete("download");
        history.replaceState(null, "", location.pathname + (params.size ? "?" + params : "") + location.hash);
    }
    latest().then(file => {
        if (file) {
            link.href = byId("installer").href = file.url;
            byId("format").textContent = file.version + (file.zip ? " (.zip)" : " (.exe)");
            for (const a of document.querySelectorAll(".release")) {
                a.href = file.url.split("/download/")[0] + "/tag/v" + file.version;
            }
            document.querySelector(".meta .release").textContent = "v" + file.version;
        } else {
            message = "fallback";
        }
        if (jump && file) {
            message = "download";
            window.location.replace(file.url);
        }
        updateStatus();
    });
}

if (typeof document !== "undefined") init();
if (typeof module !== "undefined") {
    module.exports = newest;
    module.exports.directDownload = directDownload;
}
