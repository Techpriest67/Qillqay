# Qillqay

[English](README.md) · **Español**

[![Windows x64](https://github.com/Techpriest776/Qillqay/actions/workflows/windows.yml/badge.svg?branch=main)](https://github.com/Techpriest776/Qillqay/actions/workflows/windows.yml)
[Licencia MIT](LICENSE)

## [Descargar la última versión para Windows x64](https://techpriest776.github.io/Qillqay/)

Incluye versiones preliminares. El instalador actual no tiene firma digital. [ZIP y sumas SHA-256](https://github.com/Techpriest776/Qillqay/releases)

Editor Markdown para Windows 10 y 11 x64. Escribe en una vista visual, edita el texto Markdown o abre la misma nota en dos paneles independientes. Funciona sin conexión, sin cuentas y sin telemetría.

![Barra de Qillqay con pestañas, formato y controles de vista](Fuente/vista.png)

[Todas las versiones](https://github.com/Techpriest776/Qillqay/releases) · [Manual](LEEME.txt) · [Plugins](Fuente/PLUGINS.md#plugins-de-qillqay) · [Code signing policy](SIGNING.md)

## Actualizar desde la 0.27.9 o una versión anterior

Guarda tu trabajo, cierra Qillqay y ejecuta una vez el [instalador de Windows](https://techpriest776.github.io/Qillqay/). La cuenta de GitHub cambió de nombre. Desde la **0.27.10**, Qillqay encuentra las actualizaciones por el identificador del repositorio aunque cambie el usuario.

## Modo guion

Pulsa **Alt+G** para escribir un guion en un archivo `.md`. Usa `#` para el título, `##` para una escena y `###` para un personaje. Pulsa **Enter** después del nombre para escribir el diálogo. **Ctrl+F1** abre la guía rápida.

- Pulsa **Alt+5** en un diálogo y escribe la variante en la línea de abajo, después de `//[alt]`. **Alt+6** recorre las variantes consecutivas en orden y vuelve a la frase original.
- Usa **Alt+9** para reordenar escenas o **Alt+0** para exportar las de un personaje. Marca **Incluir comentarios** para añadir las notas y variantes al PDF.

## Actualizaciones

De forma predeterminada, Qillqay busca actualizaciones en GitHub una vez al día mientras está abierto. Puedes desactivar la búsqueda diaria en **Preferencias** o consultar en cualquier momento desde **Ayuda → Buscar actualizaciones en GitHub**.

Al aceptar una actualización, Qillqay descarga el instalador y verifica su tamaño, SHA-256 y versión. Confirma el permiso de Windows para reiniciar con tus pestañas, paneles y borradores sin guardar. Si cancelas, tu trabajo sigue abierto.

**Si vienes de la 0.25.1 o anterior**, guarda tu trabajo, cierra Qillqay y ejecuta el instalador una vez. A partir de la próxima actualización podrás hacerlo desde la aplicación.

## Primeros pasos

1. Descarga el [instalador](https://techpriest776.github.io/Qillqay/). Para verificarlo, compara su SHA-256 con la línea de `Instalar Qillqay.exe` en [la versión correspondiente](https://github.com/Techpriest776/Qillqay/releases).
2. Guarda tu trabajo, cierra Qillqay y abre el archivo descargado. Elige el idioma y confirma la instalación para todos los usuarios. Necesitarás permisos de administrador.
3. Pulsa **Ctrl+N** para escribir en Visual, **Ctrl+O** para abrir un archivo y **F1** para consultar la ayuda. **Ctrl+F1** muestra los atajos de Markdown.

## Para escribir y revisar

- En Visual, pulsa **Enter** para empezar otro párrafo o **Shift+Enter** para bajar una línea. En Fuente, **Enter** inserta un solo salto de línea.
- **Ctrl+Mayús+8** muestra las marcas de formato en Visual. **Ctrl+Mayús+N** permite revisar los cambios de espaciado antes de aplicarlos.
- Al editar un fragmento, aparecen sus marcas de formato. Los archivos siguen siendo texto Markdown.
- Arrastra pestañas entre ventanas y combina Visual, Fuente y Lectura en cada panel.
- Edita tablas, pega imágenes dentro del documento o guárdalas como archivos aparte. Otros lectores pueden interpretar las imágenes incrustadas de manera distinta.
- Personaliza los temas, busca y reemplaza texto o pulsa **F11** para ocultar las barras.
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
