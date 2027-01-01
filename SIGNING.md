# Code signing policy

**English** · [Español](#política-de-firma)

**Version 0.28.17 is unsigned.** Each release must disclose its signing status and link to this page as [Code signing policy](https://github.com/Techpriest776/Qillqay/blob/main/SIGNING.md).

## Roles and review

- **Author and repository owner** — [Techpriest776](https://github.com/Techpriest776).
- **Reviewer** — [Techpriest776](https://github.com/Techpriest776) reviews external contributions and their test results before merging.
- **Proposed release approver** — [Techpriest776](https://github.com/Techpriest776) will review and manually approve each signing request once signing is available.

Team members must use multi-factor authentication on GitHub and SignPath. External contributions are built and tested without access to signing secrets.

## Build provenance

The [Windows workflow](.github/workflows/windows.yml) builds the source revision recorded by GitHub Actions. It checks product metadata and validates version tags. It cannot publish a release or request a signature.

| Workflow artifact | Contents |
| --- | --- |
| `Qillqay-app-unsigned` | `Qillqay.exe`, license and user guides |
| `Qillqay-setup-unsigned` | `Instalar Qillqay.exe` |
| `Qillqay-windows-x64` | Distribution ZIP and `SHA256SUMS.txt` |

Checksums let users verify that their files match the published build. A checksum does not authenticate the publisher.

## Publishing a numbered release

Use a vMAJOR.MINOR.PATCH tag. Prepare the release as a draft and attach the verified ZIP, SHA256SUMS.txt and an exact copy of the installer in that ZIP named Qillqay-MAJOR.MINOR.PATCH-Setup-x64.exe. Publish the draft after verification. The permanent download page (GitHub Pages, main branch, /docs) and the editor select the highest numbered build among the 20 most recent public releases, including previews. Both prefer the EXE and accept a versioned ZIP if needed. Version-specific links remain pinned.

## Signing readiness

1. Review the [Foundation terms](https://signpath.org/terms), check team MFA and include the repository, released installer and workflow links in the [application](https://signpath.org/apply).
2. After acceptance, connect only this repository to the [official GitHub integration](https://docs.signpath.io/trusted-build-systems/github). Restrict submissions to reviewed releases with manual approval. Keep the submitter token in a protected GitHub environment.
3. Configure each ZIP with an exact executable name, `ProductName = Qillqay` and the same `ProductVersion` across the build. Use GitHub Actions artifact IDs for provenance. Validate using a test policy first.
4. Sign the application, verify its Authenticode signature and rebuild the installer with that signed executable. Review the NSIS uninstaller and submit the final installer for signing separately.
5. Verify the final installer and the installed application, then regenerate the ZIP and checksums. Include the required SignPath credit in this policy and on signed release pages once the service is active.

## Privacy policy

Qillqay stores documents and settings locally. There is no telemetry. While running, the editor requests public release metadata from api.github.com once a day by default. Users can disable the daily check in Preferences or check manually in Help. No documents or paths are included. After confirmation, Qillqay downloads the installer from github.com and release-assets.githubusercontent.com and checks the size, GitHub release digest and product version before requesting installation through Windows. Tabs and drafts pass between editor processes in local memory. Optional dictionary installation contacts Windows Update or raw.githubusercontent.com after confirmation. Spelling runs locally. Following a link can pass its destination to a browser or another Windows application. Manually loaded plugins can access the network and are subject to their own privacy practices. See [Security](SECURITY.md).

---

# Política de firma

**La versión 0.28.17 se distribuye sin firma digital.** Cada publicación debe indicar si sus archivos están firmados y enlazar esta página como [Code signing policy](https://github.com/Techpriest776/Qillqay/blob/main/SIGNING.md).

## Responsabilidades

- **Autor y responsable del repositorio** — [Techpriest776](https://github.com/Techpriest776).
- **Revisión de contribuciones externas** — [Techpriest776](https://github.com/Techpriest776) revisa los cambios y los resultados de las pruebas antes de integrarlos.
- **Aprobación de firma** — [Techpriest776](https://github.com/Techpriest776) es el responsable previsto para revisar y aprobar manualmente cada solicitud al habilitar el servicio.

Las personas con permisos de firma deben usar autenticación multifactor en GitHub y SignPath. Las contribuciones externas solo ejecutan pruebas y compilaciones sin secretos de firma.

## Compilaciones verificables

El [flujo de Windows](.github/workflows/windows.yml) usa el código del commit indicado por GitHub Actions. Comprueba los metadatos de los ejecutables y la versión de las etiquetas. No publica versiones ni solicita firmas por sí solo.

| Artefacto | Contenido |
| --- | --- |
| `Qillqay-app-unsigned` | `Qillqay.exe`, manuales y licencia |
| `Qillqay-setup-unsigned` | `Instalar Qillqay.exe` |
| `Qillqay-windows-x64` | ZIP para distribución y `SHA256SUMS.txt` |

Las sumas verifican que los archivos coinciden con una compilación concreta. No identifican al editor del software.

## Antes de habilitar SignPath

1. Revisar las [condiciones de la fundación](https://signpath.org/terms), comprobar la autenticación multifactor de los responsables y presentar la [solicitud](https://signpath.org/apply) con el repositorio, la versión publicada y el flujo de compilación.
2. Tras la aceptación, vincular únicamente este repositorio a la [integración oficial para GitHub](https://docs.signpath.io/trusted-build-systems/github). Limitar la firma a versiones revisadas, con aprobación manual. Mantener el token de solicitudes en un entorno protegido de GitHub. Nunca incluirlo en el código, registros ni artefactos.
3. Definir una configuración por artefacto ZIP, con el nombre de archivo exacto y los campos `ProductName = Qillqay` y `ProductVersion` iguales en la aplicación y el instalador. Usar el identificador de artefacto generado por Actions y una política de firma de prueba antes de pasar a producción.
4. Firmar primero el editor, verificar su firma Authenticode y empaquetar el ejecutable firmado. Revisar el desinstalador de NSIS y firmar el instalador final en una segunda solicitud. No distribuir el instalador previo como si incluyera el editor firmado.
5. Verificar las firmas del paquete y del editor instalado, regenerar el ZIP y las sumas después de firmar e incluir la atribución exigida por SignPath en la política y en las versiones firmadas.

## Política de privacidad

Qillqay guarda documentos y preferencias localmente. No hay telemetría. De forma predeterminada, el editor consulta los datos públicos de las versiones en api.github.com una vez al día mientras está abierto. Puedes desactivar la consulta diaria en Preferencias o hacer una consulta manual desde Ayuda. No incluye documentos ni rutas. Al confirmar, Qillqay descarga el instalador desde github.com y release-assets.githubusercontent.com y comprueba el tamaño, el SHA-256 publicado por GitHub y la versión antes de solicitar la instalación a Windows. Las pestañas y los borradores se transfieren en la memoria local entre procesos del editor. La instalación opcional de diccionarios se conecta a Windows Update o a raw.githubusercontent.com tras tu confirmación. La revisión se hace en tu PC. Al abrir un enlace, Windows puede enviarlo al navegador u otra aplicación elegida por el usuario. Los plugins nativos que el usuario carga manualmente tienen sus propios permisos de uso de datos. Consulta [Seguridad](SECURITY.md).
