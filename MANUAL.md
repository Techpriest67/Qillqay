# Qillqay user guide

**English** · [Español](LEEME.txt)

Qillqay edits Markdown files on Windows 10 and 11 x64. It works offline, stores your notes locally and does not require an account.

## Install and start writing

[Download the Windows x64 installer](https://techpriest776.github.io/Qillqay/) or get the ZIP from [Releases](https://github.com/Techpriest776/Qillqay/releases). This preview is unsigned. To verify the download, compare the SHA-256 from PowerShell’s `Get-FileHash` with the matching release’s `SHA256SUMS.txt`. The direct EXE matches the entry for `Instalar Qillqay.exe`. If Windows blocks the program, keep the warning and wait for the issue to be resolved.

If you chose the ZIP, extract it first. Run the installer and choose a language. Installing for all users requires administrator rights. The desktop shortcut and launch options are optional. Run the installer again to repair or uninstall. Uninstalling leaves your documents, images and preferences intact. In Windows Settings, choose Qillqay as the default app for `.md` and `.markdown` if you prefer.

On first launch, press **Esc** to dismiss the quick guide and **Ctrl+N** to start writing. Choose **Language** (Idioma or Simi) in the top-left menu. **Urin qichwa, hukllachasqa** selects Unified Southern Quechua for the interface. Set **Spelling** separately. **F1** opens the guide and shortcuts. **Ctrl+F1** shows examples for Markdown or script mode.

## Updates

Use **Help → Check for updates on GitHub**. Numbered previews are included. On 0.27.9 or earlier, save your work, close Qillqay and run the current installer manually once.

Accept an update to download the installer directly. Qillqay checks the size, SHA-256 from GitHub and product version. Windows may ask for administrator permission. If you decline or verification fails, the editor stays open.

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
| Visual / Raw / Read | Ctrl+Shift+1 / Ctrl+Shift+2 / Ctrl+Shift+4 |
| Split or merge panes / Switch pane | Ctrl+Shift+3 / F6 |
| Undo / Redo | Ctrl+Z / Ctrl+Y |
| Find and replace | Ctrl+F |
| Themes / Focus mode | Ctrl+Shift+T / F11 |
| Export PDF | Ctrl+P |

Qillqay opens in **Tawantinsuyu Dark** on first launch. Updates keep your saved theme. Use the sun or moon to switch between your last light and dark themes.

A new tab starts in Visual. Click formatted text to reveal its Markdown. Raw shows the source, including HTML comments and embedded image definitions. Read prevents edits and provides search without replacement. Choose the default behavior for files opened from Windows under Preferences. Drag tabs to reorder them, move them to another window or panel, or drop them outside the tab strip to open a window. Press Esc to cancel a drag.

Each split pane has its own tabs, view and scroll position. Edit a single file in two views or open different files. The accent underline marks the active pane. Saving, searching and closing act on that pane. Merging preserves open documents.

Use the magnifiers at the bottom right, **Ctrl + wheel** or **Ctrl++ / Ctrl+-** to zoom from 50% to 200%. Click the percentage to return to 100%. Zoom affects both panes in this window and leaves your theme and PDF font size unchanged.

## Formatting and links

Right-click text to undo, redo, cut, copy, paste, select all or find text. Read mode offers Copy, Select all and Find.

In Visual mode, **Enter** leaves a blank line between paragraphs. **Shift+Enter** starts a new line without the gap. Type `---` on its own line for a horizontal rule. Press **Enter** twice to leave a list. You can scroll past the last line without adding text. In Raw, **Enter** still inserts one line break.

**View → Show formatting marks** (**Ctrl+Shift+8**) toggles ¶ for paragraphs and ↵ for line breaks in Visual. These marks stay out of your file and exports.

**Format and insert → Normalize spacing** (**Ctrl+Shift+N**) previews blank-line changes in the current Visual document. It separates headings and rules, closes gaps between list items and removes surplus blank lines. Single line breaks within prose are preserved. Choose **Apply** or **Cancel**. **Ctrl+Z** undoes the whole change. This command is unavailable in script mode.

Select text and press **Ctrl+B** for bold, **Ctrl+I** for italic, **Ctrl+Alt+U** for strikethrough, **Ctrl+Shift+K** for inline code or **Ctrl+Shift+H** for highlight. **Ctrl+1**, **Ctrl+2** and **Ctrl+3** apply headings. **Ctrl+L** creates a list and **Ctrl+Q** starts a quotation. Other readers may display the literal highlight markers.

In Visual or Raw, type `[text](destination)` or press **Ctrl+K**. With no selection, **Ctrl+K** inserts `[]()` and puts the cursor between the brackets. With text selected, it inserts `[selected text]()` and puts the cursor between the parentheses. Use **Ctrl+click** to follow a link.

Save a document before using relative paths. For example, `[Notes](Notes.md)` opens another document, `[Report](<docs/Final report.pdf>)` uses the Windows file association and `[Start](#start)` jumps to the matching heading. Web links open in your browser.

In Visual, the arrow keys skip the blank separator between paragraphs. Extra blank paragraphs are still reachable. **F11** hides the toolbars for distraction-free writing. Press **F11** or **Esc** to return.

**Ctrl+V** converts a web selection to Markdown when the clipboard contains HTML. Common headings, emphasis, links, lists, quotes, code and tables are supported. **Ctrl+Shift+V** pastes plain text. Web images use their description, with no automatic downloads.

**Ctrl+Shift+F** inserts a numbered footnote and takes you to its definition. Press it there to return. **Ctrl+click** jumps between a number and its note. New notes renumber matching numeric references in reading order. In Raw, the syntax is `[^1]` and `[^1]: Note text`.

## Tables and images

Drag to select text within a cell. Double-click a word to select it. **Ctrl+A** selects the cell text, then the whole document on a second press.

Right-click a table to edit its grid. **Ctrl+T** creates or edits a table. Select a range in the grid to add or remove multiple rows or columns. **Ctrl+Enter** applies the edit. In Preferences, choose wrapping or horizontal scrolling for wide tables.

Paste with **Ctrl+V** or **Shift+Insert**. By default pasted images are embedded in the Markdown file. To keep the text file smaller, select the separate `imagenes` folder in Preferences and share that folder alongside the document. **Ctrl+Shift+I** inserts a local image. To share older documents with linked images, use the menu command to save a copy with images and review the included paths.

- **Balanced** preserves resolution and tries JPEG at 90% quality for photographs.
- **Compact** tries 80% JPEG and may reduce the longest side to 1,600 pixels.
- **No additional compression** keeps the original PNG or JPEG when possible.

Select an image and drag a corner to resize it. Esc cancels. Right-click for preset widths or Automatic. A width such as `![Bird|75%](photo.jpg)` affects display, leaving the original image bytes intact. Embedded images use Markdown references and Base64. Some other readers do not show them.

## Saving and limits

Qillqay reads UTF-8 with or without a byte order mark. Save a new note once to enable autosave, which waits about 2.5 seconds after typing stops. If a file changes outside the editor, save a copy and compare the two versions. Keep backups of important notes.

Text is limited to 16 MiB, or 64 MiB for the full file with images. Documents above 1,048,576 UTF-16 units open in Raw. Up to 128 embedded images are supported. Local PNG, JPEG, BMP and GIF files are limited to 8 MiB and 12 megapixels each. Qillqay does not fetch remote images.

## Appearance, spelling and plugins

The default light and dark themes are Tawantinsuyu. Open **Appearance** to choose or customize a theme. You can save a copy, change the font, size and palette, or reset a preset.

### Spelling

Right-click a misspelled word to choose a suggestion or **Add to personal dictionary**. Undo a correction with **Ctrl+Z**. Qillqay keeps your words in a separate UTF-8 file per language under `%LOCALAPPDATA%\Qillqay\personal-*.txt`. To remove a word, close Qillqay and delete that line.

Choose one language under **Spelling**. Qillqay remembers it and checks your writing locally. When a dictionary is missing, the menu asks before installing it. No document text is sent. Editing works offline, including with spelling turned off.

- **Spanish (Spain)** uses es-ES only. A local es-ES Hunspell installation in Calibre can also supply it.
- **English** uses an available Windows English dictionary. The status bar shows the actual locale. If needed, the Spanish and English options offer to install Basic typing (es-ES or en-GB) through Windows Update with administrator consent.
- **Cusco-Collao** and **Unified Southern Quechua** download two separate spelling networks from [SQUOIA](https://github.com/a-rios/squoia/tree/3f3c3c253bdb2d891889e0427790e6c972870f08/morphology). Each download is under 400 kB. Qillqay checks the SHA-256 before saving and before loading the data. To remove either model, close the editor and delete collao.fst or unificado.fst from %LOCALAPPDATA%\Qillqay.
- **Chanka (experimental)** reuses the Southern network. It tries plain consonants in place of aspirated and ejective stops and recognizes a limited glossary. Expect false positives and missed errors. See the [Southern Quechua writing manual](https://repositorio.minedu.gob.pe/handle/20.500.12799/7190).

Right-click an underlined Quechua word to see up to five suggestions from the selected local dictionary. Try **huasimanta** → **wasimanta** or, in Unified Southern Quechua, **rimasharanki** → **rimachkarqanki**. Qillqay changes the text only when you choose a suggestion.

The Chanka glossary includes individual words from Wilfredo Ardito Vega, *Manual para el empleo del Quechua Chanka en la administración de justicia*, Ministerio de Cultura del Perú, Lima, 2014, ISBN 978-612-4126-20-8, via the [transcribed glossary](https://huggingface.co/datasets/somosnlp-hackathon-2026/rosettia-chanka-data/tree/f8f40b82c0d552fb3e1a0d3972add8fbe0806c0e). Reproduction is permitted with attribution. SQUOIA data remains with its original providers. Qillqay uses Mark Adler’s [puff](https://github.com/madler/zlib/tree/v1.3.1/contrib/puff) decompressor under the terms in Fuente/puff.h.

### Plugins

Only load trusted x64 plugins. They execute with your Windows permissions and can access files and the network. The editor does not load them automatically at startup. See the [plugin guide](https://github.com/Techpriest776/Qillqay/blob/main/Fuente/PLUGINS.md).

## Standalone HTML

Choose **Export standalone HTML** in the main menu. The single file includes the current theme and embedded pictures. Review the list of linked local images before including them. If an image is missing, restore it or remove the link before exporting. Footnotes link back to the text. Script comments stay out of the export.

## PDF export

Enable Microsoft Print to PDF in Windows. Press **Ctrl+P** to preview the current document, including unsaved edits. Select paper size, orientation and margins in millimeters before choosing a destination. Drag a zoomed page to pan. Reset restores 17 mm margins.

Use the theme option to retain the page background and colors. Hyperlinks are enabled by default. Turn on page numbers if needed. Tables retain their grid. Choose a separate PDF path and watch the status bar while export finishes.

## Script mode

Press **Alt+G** or click **Script mode** beside Visual to toggle it for the current document. The guide opens automatically by default. Select **Prevent this window from appearing again** to skip it. **Ctrl+F1** always opens the guide, where you can clear the checkbox to restore automatic opening. **Ctrl+Z** undoes the toggle.

Raw shows the editable HTML comment `<!-- qillqay:guion -->` at the start of the Markdown file or after YAML front matter. Removing the comment turns off script formatting. Visual, Read and PDF hide this marker. Raw shows embedded image definitions in a read-only pane. **Copy .md** includes the image data.

### Writing in Visual

Start each heading with the Markdown marker and a space. Use one hash for the title, two for a scene and three for a character. Write a plain paragraph for action.

```markdown
# The Return
// [time] 15 s
// [profile] IRENE · Traveler
## INT. STATION - DAY
Irene checks the clock.
### IRENE
(quietly)
Is the train here?
//[alt] Did the train leave already?
// [note] Pause for two seconds.
// [rev] Shorten the pause.
CUT TO:
```

**Enter** after a name or direction starts dialogue. Press **Enter** again to finish the speech or **Shift+Enter** to continue it. Type a transition in uppercase with a trailing colon. **Tab** completes names and locations. Uppercase character names from older scripts still work. Outside script mode, `###` remains a level-three heading.

| Optional shortcut | Action |
| --- | --- |
| Ctrl+1 | Mark the title. |
| Alt+1 / Alt+2 | Mark a scene or character. |
| Alt+3 / Alt+4 | Add a direction or transition. |
| Alt+5 | Insert the tag below the current dialogue line and type an alternative there. |
| Alt+6 | Cycle through consecutive alternatives in order, then return to the original line. Empty drafts are skipped. |
| Alt+9 | Jump to a scene or reorder adjacent scenes within an act. |
| Alt+0 | Choose a character to insert a cue, edit a profile or print their scenes. |

The arrow beside **Script mode** opens these tools and shows counts calculated from your text. Dialogue time assumes 145 words per minute. Shot lists total whole seconds such as `8 s` in the last column.

### Script tags

`// [time] 15 s` sets a 15-second target. Add one `//[alt]` line per version directly below the dialogue. Press **Alt+6** on the dialogue or any of its alternatives to promote the next version and move the current one to the end.

In **Preferences → Script tags**, enter two words without brackets and select **Save**. To return to `time` and `alt`, select **Restore defaults → Save**. **F1** shows your current tags.

| Language | Character profile | Note | Revision |
| --- | --- | --- | --- |
| English | `[profile]` | `[note]` | `[rev]` |
| Spanish | `[ficha]` | `[nota]` | `[revisión]` |
| Quechua | `[runamanta]` | `[yuyarina]` | `[qhawapay]` |

All views keep tags exactly as you typed them, even when you change the interface language.

**Ctrl+P** previews the script before export. Character PDFs highlight their cues. Check **Include comments** to print notes, revisions, profiles, alternate lines and timing comments. This option starts off for each export. Anyone with the Markdown file can read these comments.
