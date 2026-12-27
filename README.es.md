# Qillqay

[English](README.md) · **Español**

[![Windows x64](https://github.com/Techpriest67/Qillqay/actions/workflows/windows.yml/badge.svg?branch=main)](https://github.com/Techpriest67/Qillqay/actions/workflows/windows.yml)
[Licencia MIT](LICENSE)

## [Descargar Qillqay para Windows x64 (.exe)](https://github.com/Techpriest67/Qillqay/releases/download/v0.24.1/Qillqay-0.24.1-Setup-x64.exe)

0.24.1 · Versión preliminar sin firma digital · [ZIP](https://github.com/Techpriest67/Qillqay/releases/download/v0.24.1/Qillqay-0.24.1-windows-x64.zip) · [SHA-256](https://github.com/Techpriest67/Qillqay/releases/download/v0.24.1/SHA256SUMS.txt)

Editor Markdown para Windows 10 y 11 x64. Escribe en una vista visual, edita el texto Markdown o abre la misma nota en dos paneles independientes. Funciona sin conexión, sin cuentas y sin telemetría.

![Barra de Qillqay con pestañas, formato y controles de vista](Fuente/vista.png)

[Todas las versiones](https://github.com/Techpriest67/Qillqay/releases) · [Manual](LEEME.txt) · [Plugins](Fuente/PLUGINS.md#plugins-de-qillqay) · [Code signing policy](SIGNING.md)

## Novedades de la versión 0.24.1

En Visual, pulsa **Enter** para separar los párrafos con una línea en blanco o **Shift+Enter** para bajar una línea sin espacio adicional. En Markdown, **Enter** sigue insertando un solo salto de línea.

## Novedades de la versión 0.24.0

Qillqay se abre maximizado. **Abrir recientes** aparece debajo de **Abrir**. En **Ortografía**, elige español de España, inglés o quechua (Cusco-Collao, sureño unificado o chanka experimental). Si falta el diccionario, la aplicación pide permiso para descargarlo.

## Primeros pasos

1. Descarga el [instalador](https://github.com/Techpriest67/Qillqay/releases/download/v0.24.1/Qillqay-0.24.1-Setup-x64.exe). Para verificarlo, compara su SHA-256 con la línea de `Instalar Qillqay.exe` en [SHA256SUMS.txt](https://github.com/Techpriest67/Qillqay/releases/download/v0.24.1/SHA256SUMS.txt). Es el mismo instalador que contiene el ZIP.
2. Guarda tu trabajo, cierra Qillqay y abre el archivo descargado. Elige el idioma y confirma la instalación para todos los usuarios. Necesitarás permisos de administrador.
3. Pulsa **Ctrl+N** para escribir en Visual, **Ctrl+O** para abrir un archivo y **F1** para consultar la ayuda. **Ctrl+F1** muestra los atajos de Markdown.

## Para escribir y revisar

- Al editar un fragmento, aparecen sus marcas de formato. Los archivos siguen siendo texto Markdown.
- Arrastra pestañas entre ventanas y combina Visual, Markdown y Lectura en cada panel.
- Edita tablas, pega imágenes dentro del documento o guárdalas como archivos aparte. Otros lectores pueden interpretar las imágenes incrustadas de manera distinta.
- Personaliza los temas, busca y reemplaza texto o activa el modo de concentración con **F11**.
- Previsualiza y exporta PDF con márgenes, orientación, enlaces y colores opcionales. Requiere Microsoft Print to PDF.

Qillqay está en desarrollo. Conserva una copia de los documentos importantes y revisa las [precauciones de seguridad](SECURITY.md) antes de cargar extensiones.

## Compilar desde el código fuente

Necesitas Windows x64, Visual Studio 2022 o Build Tools con **Desarrollo para el escritorio con C++**, MSVC x64 y el SDK de Windows. El editor usa C++17, Win32, RichEdit y GDI.

Desde la raíz del repositorio en PowerShell 7, ejecuta un paso a la vez y continúa solo si terminó correctamente.

```powershell
.\Fuente\compilar.cmd validar
.\Fuente\ci.ps1
```

El primer comando compila `Qillqay.exe`, ejecuta las pruebas básicas y las de integración Win32. Para ejecutar solo las básicas usa `.\Fuente\compilar.cmd test`. La suite de integración comprueba los diccionarios y la impresora PDF cuando están disponibles.

El segundo comando descarga NSIS 3.13 y comprueba su SHA-256 antes de usarlo. Genera el instalador y deja el ZIP y sus sumas en `dist`. Con NSIS instalado puedes evitar la descarga pasando `-MakeNSIS 'C:\Program Files (x86)\NSIS\makensis.exe'`. Para crear solo el instalador usa `.\Fuente\empaquetar.ps1`.

[GitHub Actions](.github/workflows/windows.yml) prueba cada cambio en `main`, las propuestas dirigidas a esa rama y las etiquetas `v*`. La compilación se puede iniciar también desde **Actions → Windows x64 → Run workflow**.

## Contribuir

Incluye un ejemplo mínimo sin datos personales, la versión de Windows y los pasos para reproducir un problema. Si propones un cambio, añade una prueba y conserva la compatibilidad con documentos existentes. Las capturas, notas y binarios locales se excluyen del repositorio.

Qillqay se distribuye bajo la [licencia MIT](LICENSE). El instalador se genera con [NSIS](https://nsis.sourceforge.io/License), que conserva sus propias licencias.
