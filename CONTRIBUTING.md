# Contributing to Qillqay

[Español](#colaborar-con-qillqay) · [Discussions](https://github.com/Techpriest776/Qillqay/discussions) · [Report a bug](https://github.com/Techpriest776/Qillqay/issues/new/choose)

## Try a writing task

Open [The Return](examples/The%20Return.md) in Qillqay. Click “Is the train here?”, press **Alt+6** once, then **Alt+0**. Select **IRENE** and export with **Include comments** off. Compare the result with [Irene’s PDF](examples/The%20Return%20-%20Irene.pdf). You should see two scenes and the line “Did I miss the train?”

Tell us in Discussions where you hesitated or which step could be clearer. For a translation, include the menu or shortcut, the current wording and your suggestion. For Quechua, include the variety you use if relevant.

## Report a bug

[Open an issue](https://github.com/Techpriest776/Qillqay/issues/new/choose) with the version, view, shortest steps and expected and actual results. Use invented text. Remove names, file paths and private material from screenshots. Follow the [security policy](SECURITY.md) for vulnerabilities.

## Send a change

1. Fork the repository and create a branch from `main`. Keep each change focused.
2. For editor changes, add a regression test in `Fuente/pruebas.cpp` or `Fuente/validar.hpp`. Follow the [Windows build instructions](README.md#build-from-source) and run `.\Fuente\compilar.cmd validar`. For download logic, run `node --test Fuente/descarga.test.js`.
3. Open a pull request against `main`. Explain what changed, link the issue if any and list the checks you ran. Mention anything still untested. Leave installers, personal files and build output out of the patch.

## Colaborar con Qillqay

### Prueba el modo guion

Abre [The Return](examples/The%20Return.md). Haz clic en «Is the train here?», pulsa **Alt+6** una vez y luego **Alt+0**. Elige **IRENE** y exporta con **Incluir comentarios** desactivado. Compara el resultado con [el PDF de Irene](examples/The%20Return%20-%20Irene.pdf). Deben quedar dos escenas y la frase «Did I miss the train?».

En [Discussions](https://github.com/Techpriest776/Qillqay/discussions) puedes contar qué paso te hizo dudar. Si propones una traducción, indica el menú o atajo, el texto actual y tu propuesta. Para el quechua, indica la variedad si viene al caso.

### Comunica un error

[Abre un reporte](https://github.com/Techpriest776/Qillqay/issues/new/choose) con la versión, la vista, los pasos mínimos, el resultado esperado y lo que ocurrió. Usa texto inventado y oculta cualquier dato privado en las capturas. Si detectas una vulnerabilidad, sigue la [política de seguridad](SECURITY.md#seguridad).

### Propón un cambio

1. Crea una bifurcación y una rama a partir de `main`. Limita cada propuesta a un cambio concreto.
2. Si modificas el editor, añade una prueba en `Fuente/pruebas.cpp` o `Fuente/validar.hpp`. Sigue las [instrucciones de compilación](README.es.md#compilar-desde-el-código-fuente) y ejecuta `.\Fuente\compilar.cmd validar`. Para la lógica de descargas, ejecuta `node --test Fuente/descarga.test.js`.
3. Envía la propuesta a `main`. Explica el cambio, enlaza el reporte si existe e indica qué probaste y qué quedó sin comprobar. Excluye archivos personales, instaladores y compilaciones locales.
