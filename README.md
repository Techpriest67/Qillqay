# Qillqay

**English** · [Español](README.es.md)

[![Windows x64](https://github.com/Techpriest67/Qillqay/actions/workflows/windows.yml/badge.svg?branch=main)](https://github.com/Techpriest67/Qillqay/actions/workflows/windows.yml)
[MIT license](LICENSE)

## [Download Qillqay for Windows x64 (.exe)](https://github.com/Techpriest67/Qillqay/releases/download/v0.24.1/Qillqay-0.24.1-Setup-x64.exe)

0.24.1 · Unsigned pre-release · [ZIP](https://github.com/Techpriest67/Qillqay/releases/download/v0.24.1/Qillqay-0.24.1-windows-x64.zip) · [SHA-256](https://github.com/Techpriest67/Qillqay/releases/download/v0.24.1/SHA256SUMS.txt)

Qillqay is a lightweight Markdown editor for Windows 10 and 11 x64. Write visually, edit raw Markdown or open two views side by side. Your notes stay in local text files. No account, telemetry or internet connection is required.

![Qillqay toolbar with tabs, formatting controls and view options](Fuente/vista.png)

[All releases](https://github.com/Techpriest67/Qillqay/releases) · [User guide](MANUAL.md) · [Plugin API](Fuente/PLUGINS.md) · [Code signing policy](SIGNING.md)

## Changes in 0.24.1

In Visual mode, press **Enter** to start a new paragraph with a blank line, or **Shift+Enter** to start a new line without extra space. In Markdown mode, **Enter** still inserts a single line break.

## Changes in 0.24.0

Qillqay opens maximized and adds **Open recent** below **Open**. Under **Spelling**, select Spanish (Spain), English or Quechua (Cusco-Collao, Unified Southern or experimental Chanka). Missing dictionaries are downloaded only with your consent. [How spelling works](MANUAL.md#spelling).

## Get started

1. Download the [installer](https://github.com/Techpriest67/Qillqay/releases/download/v0.24.1/Qillqay-0.24.1-Setup-x64.exe). To verify it, compare its SHA-256 with the `Instalar Qillqay.exe` entry in [SHA256SUMS.txt](https://github.com/Techpriest67/Qillqay/releases/download/v0.24.1/SHA256SUMS.txt). The ZIP contains the same installer.
2. Save your work, close Qillqay and open the downloaded file. Choose English, Spanish or Quechua and confirm installation for all users. Administrator permission is required.
3. Press **Ctrl+N** for a new visual tab, **Ctrl+O** to open a file, **F1** for help or **Ctrl+F1** for the Markdown reference.

## Write and review

- Place the caret inside formatted text to reveal its Markdown markers.
- Drag tabs between windows. Combine Visual, Markdown and Reading in independently scrollable panes.
- Edit tables visually. Paste images directly into a note or keep them in a separate folder. Support for embedded images varies across Markdown readers.
- Customize themes, find and replace text, or press **F11** to focus on writing.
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
