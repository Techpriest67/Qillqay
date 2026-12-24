# Code signing policy

**Estado inicial · Sin firma digital.** La versión 0.23.5 se ofrece para evaluación. El proyecto aún no cuenta con aprobación ni certificado de SignPath Foundation. Cada publicación debe identificar el estado real de sus archivos.

## Responsabilidades

- **Autor y responsable del repositorio** — [Heretek67](https://github.com/Heretek67).
- **Revisión de contribuciones externas** — [Heretek67](https://github.com/Heretek67) revisa los cambios y los resultados de las pruebas antes de integrarlos.
- **Aprobación de firma** — [Heretek67](https://github.com/Heretek67) es el responsable previsto para revisar y aprobar manualmente cada solicitud al habilitar el servicio.

Las personas con permisos de firma deben usar autenticación multifactor en GitHub y SignPath. Las contribuciones externas solo ejecutan pruebas y compilaciones sin secretos de firma.

## Compilaciones verificables

El [flujo de Windows](.github/workflows/windows.yml) usa el código del commit indicado por GitHub Actions. Comprueba los metadatos de los ejecutables y la versión de las etiquetas. No publica versiones ni solicita firmas por sí solo.

| Artefacto | Contenido |
| --- | --- |
| `Qillqay-app-unsigned` | `Qillqay.exe`, manual y licencia |
| `Qillqay-setup-unsigned` | `Instalar Qillqay.exe` |
| `Qillqay-windows-x64` | ZIP para distribución y `SHA256SUMS.txt` |

Las sumas verifican que los archivos coinciden con una compilación concreta. No identifican al editor del software.

## Antes de habilitar SignPath

1. Revisar las [condiciones de la fundación](https://signpath.org/terms), comprobar la autenticación multifactor de los responsables y presentar la [solicitud](https://signpath.org/apply) con el repositorio, la versión publicada y el flujo de compilación.
2. Tras la aceptación, vincular únicamente este repositorio a la [integración oficial para GitHub](https://docs.signpath.io/trusted-build-systems/github). Limitar la firma a versiones revisadas, con aprobación manual. Mantener el token de solicitudes en un entorno protegido de GitHub. Nunca incluirlo en el código, registros ni artefactos.
3. Definir una configuración por artefacto ZIP, con el nombre de archivo exacto y los campos `ProductName = Qillqay` y `ProductVersion` iguales en la aplicación y el instalador. Usar el identificador de artefacto generado por Actions y una política de firma de prueba antes de pasar a producción.
4. Firmar primero el editor, verificar su firma Authenticode y empaquetar el ejecutable firmado. Revisar el desinstalador de NSIS y firmar el instalador final en una segunda solicitud. No distribuir el instalador previo como si incluyera el editor firmado.
5. Verificar las firmas del paquete y del editor instalado, regenerar el ZIP y las sumas después de firmar e incluir la atribución exigida por SignPath en la política y en las versiones firmadas.

## Privacy policy

Qillqay guarda documentos y preferencias localmente. El editor y el instalador no envían información a otros sistemas por iniciativa propia. No contienen telemetría ni actualizadores automáticos. Al abrir un enlace, Windows puede enviarlo al navegador u otra aplicación elegida por el usuario. Los plugins nativos que el usuario carga manualmente tienen sus propios permisos de uso de datos. Consulta [Seguridad](SECURITY.md).
