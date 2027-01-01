# Qillqay

[English](README.md) · **Español** · [Urin qichwa](README.qu.md) · [Manual](LEEME.txt) · [Tutoriales en vídeo (inglés)](https://www.youtube.com/playlist?list=PLGM4uYAyryCE) · [Licencia MIT](LICENSE)

Qillqay es un editor Markdown para Windows 10 y 11 x64. Escribe notas, organiza tablas y prepara guiones en archivos `.md` locales. Funciona sin conexión, sin cuenta y sin telemetría.

**[Descargar para Windows x64](https://techpriest776.github.io/Qillqay/?download=1&lang=es)** · [Página del proyecto](https://techpriest776.github.io/Qillqay/?lang=es) · [ZIP y sumas SHA-256](https://github.com/Techpriest776/Qillqay/releases/tag/v0.28.17) · [Todas las versiones](https://github.com/Techpriest776/Qillqay/releases)

Versión preliminar **0.28.17** sin firma digital · [Code signing policy](SIGNING.md#política-de-firma)

![Cuaderno «Lima frente al mar» en Qillqay con una tabla de ruta y dos tareas en el tema Tawantinsuyu Oscuro](docs/visual-es.png)

## Novedades de la 0.28.17

En **Visual** o **Fuente**, pulsa **Ctrl+K** para insertar `[]()` y escribir la etiqueta. Si ya seleccionaste texto, el cursor pasa directamente a los paréntesis vacíos. Prueba `[Ruta](Ruta.md)` o `[Viernes](#viernes)`. Usa **Ctrl+clic** para abrir el enlace. [Ver el tutorial de enlaces en inglés](https://youtu.be/0LQPR0E5qZA).

Qillqay se abre por primera vez con **Tawantinsuyu Oscuro**, incluso si Windows usa el modo claro. Al actualizar, se conserva el tema que elegiste. Pulsa **Ctrl+Mayús+T** para elegir otro.

## Ortografía e idiomas

- **Subrayado estable.** Al pulsar Enter, las palabras que siguen iguales conservan su subrayado. La revisión cubre también las líneas finales cuando hay más de 200 marcas en pantalla.
- **Sugerencias en quechua.** Haz clic derecho en una palabra subrayada para ver hasta cinco opciones. En quechua sureño unificado, prueba `rimasharanki` → `rimachkarqanki`. Tú eliges si se reemplaza.
- **Interfaz en quechua sureño unificado.** Elige **Urin qichwa, hukllachasqa** en **Idioma**. Puedes usar el menú en español y revisar un texto en quechua, o al revés.

En **Ortografía**, elige quechua sureño unificado, Cusco-Collao o Chanka (experimental). Tras descargar el diccionario, la revisión se hace en tu equipo. También puedes elegir español o inglés.

## Primeros pasos

1. Guarda tu trabajo y cierra Qillqay. Si elegiste el ZIP, extráelo. Ejecuta el instalador con permiso de administrador.
2. Pulsa **Ctrl+N** para empezar a escribir o **Ctrl+O** para abrir una nota. **F1** abre la ayuda y **Ctrl+F1** muestra la guía rápida.
3. Elige **Visual**, **Fuente** o **Lectura**. Con **Dividir** puedes consultar dos partes de la misma nota o abrir otro archivo al lado.

### Escribir y revisar

- En Visual, **Enter** empieza un párrafo y **Mayús+Enter** baja una línea. En Fuente, **Enter** baja una línea.
- Usa **Ctrl+Mayús+8** para ver las marcas de formato y **Ctrl+Mayús+N** para revisar el espaciado antes de normalizarlo.
- Pega texto web con formato en Markdown. Inserta una nota al pie numerada con **Ctrl+Mayús+F**.
- En una tabla, arrastra para seleccionar texto dentro de una celda. El doble clic selecciona una palabra y el clic derecho permite editar la tabla.
- Incrusta imágenes para llevarlas en el `.md` o guárdalas en una carpeta que puedas copiar junto al archivo. La compatibilidad con imágenes incrustadas varía entre lectores.
- Elige un tema Tawantinsuyu claro u oscuro, ajusta el zoom desde la barra inferior y pulsa **F11** para ocultar las barras.
- Exporta un HTML autónomo con imágenes y tema, o previsualiza el PDF antes de imprimirlo con **Microsoft Print to PDF**.

## Modo guion

Pulsa **Alt+G**. Usa `#` para el título, `##` para una escena y `###` para un personaje. Pulsa **Enter** después del nombre para escribir el diálogo.

![«El regreso» en el modo guion de Qillqay en español, con una escena en Lima, un diálogo alternativo y dos notas](docs/guion-es.png)

- **Alt+5** añade `//[alt]` debajo del diálogo. **Alt+6** recorre las alternativas consecutivas y vuelve al original.
- **Alt+9** permite reordenar escenas y **Alt+0** exportar las de un personaje. Marca **Incluir comentarios** para añadir notas y alternativas al PDF.

### Prueba la escena

[Descargar The Return.md](https://raw.githubusercontent.com/Techpriest776/Qillqay/main/examples/The%20Return.md) · [PDF de Irene](examples/The%20Return%20-%20Irene.pdf) · [Tutorial 03 en inglés](https://youtu.be/8CbP7aEl0ak)

El archivo ya incluye dos alternativas. Haz clic en «Is the train here?» y pulsa **Alt+6** una vez. Pulsa **Alt+0**, elige **IRENE** y exporta el PDF con **Incluir comentarios** desactivado. Deben aparecer «Did I miss the train?» y solo las dos escenas de Irene.

## Actualizaciones

Abre **Ayuda → Buscar actualizaciones en GitHub**. La consulta diaria es opcional y se configura en **Preferencias**. Qillqay verifica el tamaño, la suma SHA-256 y la versión del instalador. Al aceptar el permiso de Windows, recuperas las pestañas, paneles y borradores de esa ventana.

Si usas la **0.27.9 o una versión anterior**, guarda tus documentos, cierra el editor e instala la actualización manualmente una vez.

Qillqay está en desarrollo. Conserva una copia de tus documentos importantes. Antes de cargar una extensión, consulta la [API de plugins](Fuente/PLUGINS.md#plugins-de-qillqay) y las [precauciones de seguridad](SECURITY.md#seguridad).

## Compilar desde el código fuente

[![Compilación y pruebas en Windows x64](https://github.com/Techpriest776/Qillqay/actions/workflows/windows.yml/badge.svg?branch=main)](https://github.com/Techpriest776/Qillqay/actions/workflows/windows.yml)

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

[Hacer una pregunta](https://github.com/Techpriest776/Qillqay/discussions) · [Comunicar un error](https://github.com/Techpriest776/Qillqay/issues/new/choose) · [Guía de colaboración](CONTRIBUTING.md#colaborar-con-qillqay)

Incluye un ejemplo mínimo sin datos personales, la versión de Windows y los pasos para reproducir un problema. Si propones un cambio, añade una prueba y conserva la compatibilidad con documentos existentes. Las capturas de prueba, notas privadas y binarios locales se excluyen del repositorio.

Qillqay se distribuye bajo la [licencia MIT](LICENSE). El instalador se genera con [NSIS](https://nsis.sourceforge.io/License), que conserva sus propias licencias.
