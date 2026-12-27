# Qillqay user guide

**English** · [Español](LEEME.txt)

Qillqay edits Markdown files on Windows 10 and 11 x64. It works offline, stores your notes locally and does not require an account.

## Install and start writing

Download the Windows x64 ZIP and SHA256SUMS.txt from [Releases](https://github.com/Techpriest67/Qillqay/releases). Run `Get-FileHash .\Qillqay-0.26.0-windows-x64.zip` in PowerShell and compare it with the ZIP entry. Version 0.26.0 is experimental and unsigned. If Windows blocks the program, keep the warning and wait for the issue to be resolved.

Extract the ZIP, open **Instalar Qillqay.exe** and choose a language. Installing for all users requires administrator rights. The desktop shortcut and launch options are optional. Run the installer again to repair or uninstall. Uninstalling leaves your documents, images and preferences intact. In Windows Settings, choose Qillqay as the default app for `.md` and `.markdown` if you prefer.

When you start without a document for the first time, press **Esc** to close the quick guide. Open the top-left menu to change the language under **Language** (Idioma in Spanish, Simi in Quechua). **F1** opens read-only help in the selected language. **Ctrl+F1** shows Markdown examples.

## Updates

[Download the newest Windows build](https://techpriest67.github.io/Qillqay/) or use **Help → Check for updates on GitHub**. Numbered previews are included. On 0.25.1 or earlier, save your work, close Qillqay and run the installer manually.

Starting with 0.26.0, accept an update to download the installer directly. Qillqay checks the size, SHA-256 from GitHub and product version. Windows may ask for administrator permission. If you decline or verification fails, the editor stays open.

After setup, Qillqay restores this window’s tabs in order, including split views, unsaved drafts, images and undo history. The session passes directly between editors in memory. Other windows stay open. If the new editor cannot restore the session, save your work in the original window before restarting manually. This handoff applies only to in-app updates.

By default, Qillqay checks GitHub in the background once a day while running. Turn this off in **Preferences → Check GitHub for updates daily**. If you already disabled daily checks, they stay off after upgrading. The editor works offline. Checks request public release metadata only. No document content or paths are sent.

## Documents and views

Qillqay starts maximized. **Open recent** sits directly below **Open** and remembers up to ten paths per Windows account. Opening a file or saving manually moves it to the top. **Clear history** removes the list from HKCU\Software\Qillqay\RecentFiles and keeps every file.

| Action | Shortcut |
| --- | --- |
| New tab / Open | Ctrl+N / Ctrl+O |
| Save / Save as | Ctrl+S / Ctrl+Shift+S |
| Close tab / Exit | Ctrl+W / Alt+F4 |
| Next / Previous tab | Ctrl+Tab / Ctrl+Shift+Tab |
| Visual / Markdown / Reading | Ctrl+Shift+1 / Ctrl+Shift+2 / Ctrl+Shift+4 |
| Split or merge panes / Switch pane | Ctrl+Shift+3 / F6 |
| Undo / Redo | Ctrl+Z / Ctrl+Y |
| Find and replace | Ctrl+F |
| Themes / Focus mode | Ctrl+Shift+T / F11 |
| Export PDF | Ctrl+P |

A new tab starts in Visual. Click formatted text to reveal its Markdown. Markdown shows all the source. Reading prevents edits and provides search without replacement. Choose the default behavior for files opened from Windows under Preferences. Drag tabs to reorder them, move them to another window or panel, or drop them outside the tab strip to open a window. Press Esc to cancel a drag.

Each split pane has its own tabs, view and scroll position. Edit a single file in two views or open different files. The accent underline marks the active pane. Saving, searching and closing act on that pane. Merging preserves open documents.

## Formatting and links

In Visual mode, **Enter** leaves a blank line between paragraphs. **Shift+Enter** starts a new line without the gap. In Markdown mode, **Enter** still inserts one line break.

Select text and press **Ctrl+B** for bold, **Ctrl+I** for italic, **Ctrl+Alt+U** for strikethrough, **Ctrl+Shift+K** for inline code or **Ctrl+Shift+H** for highlight. **Ctrl+1**, **Ctrl+2** and **Ctrl+3** apply headings. **Ctrl+L** creates a list and **Ctrl+Q** starts a quotation. Other readers may display the literal highlight markers.

Use **Ctrl+K** to add a link and **Ctrl+click** to follow it. Save a document before using relative paths. For example, `[Notes](Notes.md)` opens another document, `[Report](<docs/Final report.pdf>)` uses the Windows file association and `[Start](#start)` jumps to the matching heading. Web links open in your browser.

## Tables and images

Press **Ctrl+T** to create a table or double-click an existing table to open its grid. Select a range to add or remove multiple rows or columns. **Ctrl+Enter** applies the edit. In Preferences, choose wrapping or horizontal scrolling for wide tables.

Paste with **Ctrl+V** or **Shift+Insert**. By default pasted images are embedded in the Markdown file. To keep the text file smaller, select the separate `imagenes` folder in Preferences and share that folder alongside the document. **Ctrl+Shift+I** inserts a local image. To share older documents with linked images, use the menu command to save a copy with images and review the included paths.

- **Balanced** preserves resolution and tries JPEG at 90% quality for photographs.
- **Compact** tries 80% JPEG and may reduce the longest side to 1,600 pixels.
- **No additional compression** keeps the original PNG or JPEG when possible.

Select an image and drag a corner to resize it. Esc cancels. Right-click for preset widths or Automatic. A width such as `![Bird|75%](photo.jpg)` affects display, leaving the original image bytes intact. Embedded images use Markdown references and Base64. Some other readers do not show them.

## Saving and limits

Qillqay reads UTF-8 with or without a byte order mark. Save a new note once to enable autosave, which waits about 2.5 seconds after typing stops. If a file changes outside the editor, save a copy and compare the two versions. Keep backups of important notes.

Text is limited to 16 MiB, or 64 MiB for the full file with images. Documents above 1,048,576 UTF-16 units open in Markdown. Up to 128 embedded images are supported. Local PNG, JPEG, BMP and GIF files are limited to 8 MiB and 12 megapixels each. Qillqay does not fetch remote images.

## Appearance, spelling and plugins

Open **Appearance** to choose or customize a theme. You can save a copy, change the font, size and palette, or reset a preset.

### Spelling

Choose one language under **Spelling**. Qillqay remembers it and checks your writing locally. When a dictionary is missing, the menu asks before installing it. No document text is sent. Editing works offline, including with spelling turned off.

- **Spanish (Spain)** uses es-ES only. A local es-ES Hunspell installation in Calibre can also supply it.
- **English** uses an available Windows English dictionary. The status bar shows the actual locale. If needed, the Spanish and English options offer to install Basic typing (es-ES or en-GB) through Windows Update with administrator consent.
- **Cusco-Collao** and **Unified Southern Quechua** download two separate spelling networks from [SQUOIA](https://github.com/a-rios/squoia/tree/3f3c3c253bdb2d891889e0427790e6c972870f08/morphology). Each download is under 400 kB. Qillqay checks the SHA-256 before saving and before loading the data. To remove either model, close the editor and delete collao.fst or unificado.fst from %LOCALAPPDATA%\Qillqay.
- **Chanka (experimental)** reuses the Southern network. It tries plain consonants in place of aspirated and ejective stops and recognizes a limited glossary. Expect false positives and missed errors. See the [Southern Quechua writing manual](https://repositorio.minedu.gob.pe/handle/20.500.12799/7190).

The Chanka glossary includes individual words from Wilfredo Ardito Vega, *Manual para el empleo del Quechua Chanka en la administración de justicia*, Ministerio de Cultura del Perú, Lima, 2014, ISBN 978-612-4126-20-8, via the [transcribed glossary](https://huggingface.co/datasets/somosnlp-hackathon-2026/rosettia-chanka-data/tree/f8f40b82c0d552fb3e1a0d3972add8fbe0806c0e). Reproduction is permitted with attribution. SQUOIA data remains with its original providers. Qillqay uses Mark Adler’s [puff](https://github.com/madler/zlib/tree/v1.3.1/contrib/puff) decompressor under the terms in Fuente/puff.h.

### Plugins

Only load trusted x64 plugins. They execute with your Windows permissions and can access files and the network. The editor does not load them automatically at startup. See the [plugin guide](https://github.com/Techpriest67/Qillqay/blob/main/Fuente/PLUGINS.md).

## PDF export

Enable Microsoft Print to PDF in Windows. Press **Ctrl+P** to preview the current document, including unsaved edits. Select paper size, orientation and margins in millimeters before choosing a destination. Drag a zoomed page to pan. Reset restores 17 mm margins.

Use the theme option to retain the page background and colors. Hyperlinks are enabled by default. Turn on page numbers if needed. Tables retain their grid. Choose a separate PDF path and watch the status bar while export finishes.
