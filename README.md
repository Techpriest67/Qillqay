# Qillqay

**English** · [Español](README.es.md)

[![Windows x64](https://github.com/Techpriest776/Qillqay/actions/workflows/windows.yml/badge.svg?branch=main)](https://github.com/Techpriest776/Qillqay/actions/workflows/windows.yml)
[MIT license](LICENSE)

## [Download the latest version for Windows x64](https://techpriest776.github.io/Qillqay/)

Includes previews. The current installer is unsigned. [ZIP and SHA-256 checksums](https://github.com/Techpriest776/Qillqay/releases)

Qillqay is a lightweight Markdown editor for Windows 10 and 11 x64. Write visually, edit raw Markdown or open two views side by side. Your notes stay in local text files. No account, telemetry or internet connection is required.

![Qillqay toolbar with tabs, formatting controls and view options](Fuente/vista.png)

[All releases](https://github.com/Techpriest776/Qillqay/releases) · [User guide](MANUAL.md) · [Plugin API](Fuente/PLUGINS.md) · [Code signing policy](SIGNING.md)

## Updating from 0.27.9 or earlier

Save your work, close Qillqay and run the [Windows installer](https://techpriest776.github.io/Qillqay/) once. The GitHub account has been renamed. Starting with **0.27.10**, Qillqay finds updates by repository ID even if the account name changes.

## Script mode

Press **Alt+G** to write a script in a regular `.md` file. Use `#` for the title, `##` for a scene and `###` for a character. Press **Enter** after a character name to write dialogue. **Ctrl+F1** opens the [script reference](MANUAL.md#script-mode) in the editor.

- Press **Alt+5** on a line of dialogue to type an alternative directly below it after `//[alt]`. **Alt+6** cycles through consecutive alternatives in order and returns to the original line.
- Use **Alt+9** to reorder scenes or **Alt+0** to export a character’s scenes. Select **Include comments** to add notes and alternate lines to the PDF.

## Updates

Qillqay checks GitHub for updates once a day by default while the app is running. You can turn this off in **Preferences** or check anytime under **Help → Check for updates on GitHub**.

When you accept an update, Qillqay downloads the installer, checks its size, SHA-256 and version, and asks Windows to install it. Approve the Windows prompt to restart with your tabs, split panes and unsaved drafts. Cancelling leaves your work open.

**Upgrading from 0.25.1 or earlier?** Save your work, close the editor and run the installer once. In-app installation starts with the next update.

## Get started

1. Download the [installer](https://techpriest776.github.io/Qillqay/). To verify it, compare its SHA-256 with the `Instalar Qillqay.exe` entry in the [matching release](https://github.com/Techpriest776/Qillqay/releases).
2. Save your work, close Qillqay and open the downloaded file. Choose English, Spanish or Quechua and confirm installation for all users. Administrator permission is required.
3. Press **Ctrl+N** for a new visual tab, **Ctrl+O** to open a file, **F1** for help or **Ctrl+F1** for the Markdown reference.

## Write and review

- In Visual, press **Enter** for a new paragraph or **Shift+Enter** for a single line break. In Raw, **Enter** inserts a single line break.
- **Ctrl+Shift+8** shows formatting marks in Visual. **Ctrl+Shift+N** previews spacing changes before you apply them.
- Place the caret inside formatted text to reveal its Markdown markers.
- Drag tabs between windows. Combine Visual, Raw and Read in independently scrollable panes.
- Edit tables visually. Paste images directly into a note or keep them in a separate folder. Support for embedded images varies across Markdown readers.
- Customize themes, find and replace text, or press **F11** to hide the toolbars.
- Preview PDFs with adjustable margins, page orientation, hyperlinks and optional theme colors. Requires Microsoft Print to PDF.

This is experimental software. Back up important documents and read the [security notes](SECURITY.md) before loading native plugins.

## Build from source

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

Please include the Windows version, steps to reproduce and a minimal example without private data. For code changes, add a regression test and preserve existing Markdown documents. Local notes, captures and generated binaries are excluded from version control.

Qillqay is released under the [MIT license](LICENSE). The installer is built with [NSIS](https://nsis.sourceforge.io/License), which retains its own licenses.
