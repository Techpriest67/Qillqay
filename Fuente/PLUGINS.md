# Plugins de Qillqay

La API 1 permite extender Qillqay con una DLL nativa de Windows x64. El encabezado [qillqay_plugin.h](qillqay_plugin.h) define el contrato binario en C. [ejemplo_plugin.cpp](ejemplo_plugin.cpp) implementa un comando que convierte la selección a mayúsculas. No se necesitan bibliotecas externas.

## Probar el ejemplo

1. Compila con `compilar.cmd validar` desde Fuente. El script también genera `Mayusculas.dll` y la utiliza en un proceso de prueba.
2. Abre Qillqay, escribe «área Perú» y selecciona «área».
3. En **☰ → Plugins → Cargar plugin local…** elige Mayusculas.dll. Verifica la ruta antes de aceptar.
4. Usa **Plugins → Aa → Selección a mayúsculas**. El texto debe quedar como «ÁREA Perú». Ctrl+Z lo revierte.
5. Cierra esa instancia de Qillqay para descargar las extensiones. La siguiente sesión comienza sin plugins.

Para compilar solo el ejemplo desde una consola de desarrollador x64 de Visual Studio, ejecuta en esta carpeta

```bat
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /MT /O1 /DUNICODE /D_UNICODE /LD ejemplo_plugin.cpp /Fe:Mayusculas.dll /link user32.lib
```

## Contrato de la API 1

- Define `QILLQAY_EXPORT`, incluye el encabezado e implementa `QillqayPluginInit` con enlace C y convención WINAPI. No hagas trabajo pesado en DllMain.
- Comprueba `version` y `size` antes de usar la API del editor. Devuelve un puntero estable a `QillqayPlugin` con nombre, versión, tamaño, número de comandos y callbacks. Si no puedes iniciar, devuelve nullptr.
- Los punteros a estructuras y etiquetas deben seguir siendo válidos durante la sesión. El plugin mantiene su propia memoria. No cruces excepciones de C++ por la interfaz.
- Se admiten hasta 64 bibliotecas con 64 comandos cada una. Se puede omitir el menú usando cero comandos. El nombre de cada comando se consulta al abrir el menú. Usa `language()` para ofrecer es, en y qu.
- Ejecuta las funciones del host desde el hilo de interfaz. Las tareas largas pueden ejecutarse en otro hilo si entregan su resultado al hilo principal. No bloquees el bucle de mensajes.
- `read(nullptr,0)` devuelve el número de unidades UTF-16 incluido el NUL. Reserva el espacio y llama de nuevo. `selection` devuelve el intervalo [inicio, fin) en el Markdown original, con saltos LF. El texto visible puede tener menos caracteres. `path` devuelve una ruta prestada y puede estar vacía. Copia la ruta si necesitas conservarla.
- `replace` modifica un intervalo con soporte de deshacer y autoguardado. Devuelve FALSE ante intervalos inválidos o si el documento está en lectura. No retengas índices tras un cambio de documento.
- El callback de eventos opcional recibe Q_DOCUMENT, Q_CHANGE, Q_SAVED, Q_LANGUAGE y Q_CLOSING. Las notificaciones se agrupan y reflejan el estado activo al despacharse. Consulta el documento actual en vez de contar eventos. Libera recursos, retira tus subclases y finaliza tus trabajadores antes de cerrar.
- Los identificadores HWND del marco, editor y panel de lectura permiten personalizar ventanas y comandos mediante Win32. En Dividida, `editor` es el control izquierdo y `preview` el derecho. Ambos pueden editar o mostrar texto de solo lectura. Las funciones `read`, `selection`, `replace` y `path` trabajan sobre el documento del panel activo. La API de texto mantiene coherentes el historial y la representación Markdown. Cambiar una ventana directamente puede invalidar esa coherencia.

## Confianza y distribución

Una DLL se ejecuta en el mismo proceso que la aplicación, con todos los permisos de la cuenta. Puede acceder a documentos, disco y red, cambiar la interfaz o provocar un cierre. La advertencia de carga identifica el archivo y no certifica su seguridad. Revisa el código y la procedencia de cada plugin. La aplicación no instala plugins desde Internet ni los carga al abrir documentos o iniciar una sesión normal. La prueba de compilación solo carga el ejemplo recién compilado.

Los autores pueden escribir sus propias extensiones en cualquier lenguaje capaz de exponer esta ABI. Documenta dependencias y versión de la API. El usuario debe decidir la licencia del proyecto y de los ejemplos antes de su publicación.
