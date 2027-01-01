# Qillqay

**English** · [Español](README.es.md) · [Urin qichwa](README.qu.md) · [User guide](MANUAL.md) · [Video tutorials](https://www.youtube.com/playlist?list=PLGM4uYAyryCE) · [MIT license](LICENSE)

Qillqay is a lightweight Markdown editor for Windows 10 and 11 x64. Write notes, edit tables and draft scripts in local `.md` files. It works offline with no account or telemetry.

**[Download for Windows x64](https://techpriest776.github.io/Qillqay/?download=1&lang=en)** · [Project website](https://techpriest776.github.io/Qillqay/?lang=en) · [ZIP and SHA-256 checksums](https://github.com/Techpriest776/Qillqay/releases/tag/v0.28.17) · [All releases](https://github.com/Techpriest776/Qillqay/releases)

**0.28.17** · Unsigned preview · [Code signing policy](SIGNING.md)

![The travel journal “Lima by the Sea” with a route table and checklist in Tawantinsuyu Dark](docs/visual-en.png)

## What's new in 0.28.17

In **Visual** or **Raw**, press **Ctrl+K** to insert `[]()` and type the label. If you already selected text, the cursor goes straight to the empty parentheses. Try `[Route](Route.md)` or `[Friday](#friday)`. Hold **Ctrl** and click to open the link. [Watch the links tutorial](https://youtu.be/0LQPR0E5qZA).

Qillqay opens in **Tawantinsuyu Dark** on first launch, even when Windows uses light mode. Updates keep your saved theme. Press **Ctrl+Shift+T** to choose another.

## Spelling and languages

- **Steady spelling underlines.** Pressing Enter keeps the marks on unchanged words in place. The checker now covers the last lines even when more than 200 words on screen are underlined.
- **Quechua suggestions.** Right-click an underlined word to see up to five options. In Unified Southern Quechua, try `rimasharanki` → `rimachkarqanki`. You choose whether to replace it.
- **Unified Southern Quechua interface.** Choose **Urin qichwa, hukllachasqa** under **Language**. You can also keep the menus in English while checking a Quechua document.

Under **Spelling**, choose Unified Southern Quechua, Cusco-Collao or Chanka (experimental). Once you download a dictionary, spelling runs on your computer. English and Spanish are also available.

## Get started

1. Save your work and close Qillqay. If you chose the ZIP, extract it. Run the installer with administrator permission.
2. Press **Ctrl+N** to start writing or **Ctrl+O** to open a note. **F1** opens Help and **Ctrl+F1** shows the quick reference.
3. Choose **Visual**, **Raw** or **Read**. Use **Split** to view two parts of the same note or open another file alongside it.

### Write and review

- In Visual, press **Enter** for a new paragraph or **Shift+Enter** for a single line break. In Raw, **Enter** inserts a single line break.
- **Ctrl+Shift+8** shows formatting marks. **Ctrl+Shift+N** previews spacing changes before you apply them.
- Paste formatted web content as Markdown. Insert a numbered footnote with **Ctrl+Shift+F**.
- Drag to select text within a table cell. Double-click a word to select it or right-click to edit the table.
- Embed images to keep them inside the `.md` file or save them in a folder you can copy alongside it. Support for embedded images varies across readers.
- Choose a light or dark Tawantinsuyu theme, zoom from the status bar and press **F11** to hide the toolbars.
- Export one standalone HTML file with your images and theme, or preview a PDF before printing with **Microsoft Print to PDF**.

## Script mode

Press **Alt+G**. Use `#` for the title, `##` for a scene and `###` for a character. Press **Enter** after a character name to write dialogue.

![Qillqay in English showing The Return in Script mode, with Irene’s dialogue, an alternate line and a timing note](docs/script-en.png)

- **Alt+5** adds `//[alt]` below the dialogue. **Alt+6** cycles through consecutive alternatives and returns to the original line.
- **Alt+9** lets you reorder scenes and **Alt+0** exports a character’s scenes. Select **Include comments** to add notes and alternatives to the PDF.

### Try the scene

[Download The Return.md](https://raw.githubusercontent.com/Techpriest776/Qillqay/main/examples/The%20Return.md) · [Irene’s PDF](examples/The%20Return%20-%20Irene.pdf) · [Tutorial 03](https://youtu.be/8CbP7aEl0ak)

The two alternatives are already in the file. Click “Is the train here?” and press **Alt+6** once. Press **Alt+0**, choose **IRENE** and export the PDF with **Include comments** off. You should see “Did I miss the train?” and only Irene’s two scenes.

## Updates

Open **Help → Check for updates on GitHub**. Manage optional daily checks in **Preferences**. Qillqay verifies the installer’s size, SHA-256 and version. Approve the Windows prompt to restart with your tabs, split panes and unsaved drafts.

On **0.27.9 or earlier**, save your work, close the editor and run the installer manually once.

Qillqay is experimental. Keep backups of important documents. Review the [plugin API](Fuente/PLUGINS.md) and [security notes](SECURITY.md) before loading native plugins.

## Build from source

[![Windows x64 build and tests](https://github.com/Techpriest776/Qillqay/actions/workflows/windows.yml/badge.svg?branch=main)](https://github.com/Techpriest776/Qillqay/actions/workflows/windows.yml)

Use Windows x64, Visual Studio 2022 or Build Tools with **Desktop development with C++**, MSVC x64 and the Windows SDK. Qillqay uses C++17, Win32, RichEdit and GDI.

From the repository root, run these commands in PowerShell 7. Check that each succeeds before continuing.

```powershell
.\Fuente\compilar.cmd validar
.\Fuente\ci.ps1
```

The first command builds `Qillqay.exe` and runs the core and Win32 integration tests. For core tests alone, use `.\Fuente\compilar.cmd test`. Integration tests exercise spell checking and PDF printing when the corresponding Windows components are available.

The second command downloads NSIS 3.13 and verifies its SHA-256 before use. It creates `Instalar Qillqay.exe` in the project root and a distribution ZIP and checksums in `dist`. To build offline with an existing NSIS installation, pass `-MakeNSIS 'C:\Program Files (x86)\NSIS\makensis.exe'`. Use `.\Fuente\empaquetar.ps1` for just the installer.

[GitHub Actions](.github/workflows/windows.yml) runs on pushes to `main`, pull requests targeting `main`, version tags matching `v*` and manual runs from **Actions → Windows x64 → Run workflow**.

## Contribute

[Ask a question](https://github.com/Techpriest776/Qillqay/discussions) · [Report a bug](https://github.com/Techpriest776/Qillqay/issues/new/choose) · [Contributor guide](CONTRIBUTING.md)

Please include the Windows version, steps to reproduce and a minimal example without private data. For code changes, add a regression test and preserve existing Markdown documents. Private notes, test captures and generated binaries are excluded from version control.

Qillqay is released under the [MIT license](LICENSE). The installer is built with [NSIS](https://nsis.sourceforge.io/License), which retains its own licenses.
