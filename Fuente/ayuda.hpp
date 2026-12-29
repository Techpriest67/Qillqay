#pragma once
#include "markdown.hpp"
// UTF-16 for Win32. Keep key names identical to the accelerator dispatch table.
inline int uiLanguage=0;
inline const wchar_t* tx(const wchar_t* es,const wchar_t* en,const wchar_t* qu){
    return uiLanguage==1?en:uiLanguage==2?qu:es;
}
inline std::wstring manual(const md::ScriptWords& words=md::defaultWords){
    std::wstring s=L"# Qillqay  ·  ";
    s+=tx(L"Ayuda y comandos",L"Help and commands",L"Yanapay, kamachiykuna");
    s+=L"\n";
    auto title=[&](const wchar_t* es,const wchar_t* en,const wchar_t* qu){s+=L"\n## ";s+=tx(es,en,qu);s+=L"\n";};
    auto row=[&](const wchar_t* key,const wchar_t* es,const wchar_t* en,const wchar_t* qu){
        if(*key){s+=L"**";s+=key;s+=L"**    ";}
        s+=tx(es,en,qu);s+=L"\n";
    };
    row(L"Ctrl+N",L"Nuevo      **Ctrl+O** Abrir      **Ctrl+F** Buscar      **Ctrl+F1** Guía rápida",L"New      **Ctrl+O** Open      **Ctrl+F** Find      **Ctrl+F1** Quick guide",L"Musuq      **Ctrl+O** Kichay      **Ctrl+F** Maskay      **Ctrl+F1** Utqay yanapay");
    row(L"Ctrl + clic",L"[Imágenes](#imágenes)  ·  [Tablas](#tablas)  ·  [Enlaces](#enlaces)  ·  [Formato](#formato)  ·  [Temas](#temas)  ·  [Modo guion](#modo-guion)",L"[Images](#images)  ·  [Tables](#tables)  ·  [Links](#links)  ·  [Formatting](#formatting)  ·  [Themes](#themes)  ·  [Script mode](#script-mode)",L"[Rikch’aykuna](#rikchaykuna)  ·  [Tawa kuchukuna](#tawa-kuchukuna)  ·  [Tinkinakuna](#tinkinakuna)  ·  [Sumachay](#sumachay)  ·  [Llimp’ikuna](#llimpikuna)  ·  [Guion qillqay](#guion-qillqay)");
    title(L"Iconos de la barra",L"Toolbar icons",L"Sananpakuna");
    s+=tx(L"![Botones y funciones](barra.png)\n",L"![Buttons and actions](barra.png)\n",L"![Sananpakuna](barra.png)\n");
    row(L"+ / Ctrl+N",L"Abre una pestaña en **Visual**. Esta ayuda es de solo lectura.",L"Opens a tab in **Visual**. This guide is read-only.",L"**Rikuy** nisqapi musuq raphita kichan. Kay yanapayqa ñawirinallapaqmi.");
    title(L"Imágenes",L"Images",L"Rikch’aykuna");
    row(L"Ctrl+V",L"Pegar imagen      **Ctrl+Shift+I** Insertar desde un archivo",L"Paste image      **Ctrl+Shift+I** Insert from file",L"Rikch’ayta k’askachiy      **Ctrl+Shift+I** Kichay");
    row(L"",L"`![Atardecer](lima.png)`",L"`![Sunset](lima.png)`",L"`![Inti haykuy](lima.png)`");
    s+=tx(L"![Atardecer](lima.png)\n",L"![Sunset](lima.png)\n",L"![Inti haykuy](lima.png)\n");
    row(L"",L"En Visual, arrastra una esquina. Clic derecho para elegir el ancho.",L"In Visual, drag a corner. Right-click to set the width.",L"Rikuypi k’uchunta aysay. Paña ñit’iy anchunta akllanaykipaq.");
    row(L"",L"**Preferencias** → Guardar dentro del .md o en una carpeta y ajustar la compresión.",L"**Preferences** → Embed images or use a folder and choose compression.",L"**Akllanakuna** → .md ukhupi utaq wayaqapi waqaychay. Huch’uyachiy.");
    title(L"Tablas",L"Tables",L"Tawa kuchukuna");
    row(L"Ctrl+T",L"Crear o editar. Elige cuántas filas o columnas añadir o quitar.",L"Create or edit. Choose how many rows or columns to add or remove.",L"Ruray utaq tikray. Hayka wachuta saywatawan yapayta utaq qichuyta akllay.");
    s+=tx(L"| Lugar | Hora | Actividad |\n|---|---:|---|\n| **Miraflores** | 07:30 | Caminata |\n| **Barranco** | 09:00 | Fotos |\n",
          L"| Place | Time | Activity |\n|---|---:|---|\n| **Miraflores** | 07:30 | Walk |\n| **Barranco** | 09:00 | Photos |\n",
          L"| Kiti | Pacha | Ruway |\n|---|---:|---|\n| **Miraflores** | 07:30 | Puriy |\n| **Barranco** | 09:00 | Rikch’aykuna |\n");
    row(L"Tab / Shift+Tab",L"Avanzar o volver. **Enter** Bajar. **F2** Editar celda.",L"Next or previous cell. **Enter** Move down. **F2** Edit cell.",L"Ñawpaqman utaq qhipaman. **Enter** Urayman. **F2** Tikray.");
    row(L"Ctrl+Enter / Esc",L"Aplicar o cancelar. **Shift + rueda** Desplazar una tabla ancha.",L"Apply or cancel. **Shift + wheel** Scroll a wide table.",L"Churay utaq saqiy. **Shift + rueda** Ancha tawa kuchuta kuyuchiy.");
    row(L"",L"**Preferencias → Tablas** Ajustar texto o desplazar horizontalmente.",L"**Preferences → Tables** Wrap text or scroll sideways.",L"**Akllanakuna → Tawa kuchukuna** Qillqata allichay utaq waqtaman kuyuchiy.");
    title(L"Enlaces",L"Links",L"Tinkinakuna");
    row(L"Ctrl+K",L"Insertar enlace      **Ctrl + clic** Abrir archivo, página o sección",L"Insert link      **Ctrl + click** Open a file, page or section",L"Tinkinata yapay      **Ctrl + clic** Kichay");
    row(L"",L"`[Notas](Notas.md)`    `[Sección](guia.html#inicio)`    [Volver arriba](#qillqay-·-ayuda-y-comandos)",L"`[Notes](Notes.md)`    `[Section](guide.html#start)`    [Back to top](#qillqay-·-help-and-commands)",L"`[Qillqa](Notas.md)`    `[T’aqa](guia.html#inicio)`    [Hanayman](#qillqay-·-yanapay-kamachiykuna)");
    title(L"Formato",L"Formatting",L"Sumachay");
    row(L"Enter / Shift+Enter",L"En Visual, nuevo párrafo o salto de línea sin espacio extra.",L"In Visual, start a paragraph or break the line without extra spacing.",L"Visual nisqapi, musuq rimay qutu utaq musuq sinri.");
    row(L"Ctrl+B / Ctrl+I",L"**Negrita** o *cursiva*",L"**Bold** or *italic*",L"**Raku** utaq *kinrasqa*");
    row(L"Ctrl+0 / Ctrl+1, 2, 3",L"Párrafo o título. **Ctrl+H** Alternar H2, H3 y párrafo.",L"Paragraph or heading. **Ctrl+H** Cycle H2, H3 and paragraph.",L"Rimay qutu utaq uma suti. **Ctrl+H** H2, H3, rimay qutu.");
    row(L"Ctrl+Alt+U",L"~~Tachar~~    **Ctrl+Shift+K** `Código`    **Ctrl+Shift+H** ==Resaltar==",L"~~Strike~~    **Ctrl+Shift+K** `Code`    **Ctrl+Shift+H** ==Highlight==",L"~~Chakay~~    **Ctrl+Shift+K** `Código`    **Ctrl+Shift+H** ==K’anchay==");
    row(L"Ctrl+L / Ctrl+Q",L"Viñetas o cita. **Aa** Más formatos, numeración y tareas.",L"Bullets or quote. **Aa** More formats, numbering and tasks.",L"Chikukuna utaq rimay. **Aa** Yupasqa sinri, ruwaykuna.");
    title(L"Documentos y pestañas",L"Documents and tabs",L"Qillqakuna, raphikuna");
    row(L"☰",L"**Abrir recientes** muestra los últimos diez archivos. **Borrar historial** conserva tus documentos.",L"**Open recent** lists the last ten files. **Clear history** keeps your documents.",L"**Qhipa qillqakunata kichay** chunka qillqata rikuchin. **Lista pichay** qillqaykikunata waqaychan.");
    row(L"Ctrl+S / Ctrl+Shift+S",L"Guardar o guardar como. El punto indica cambios pendientes.",L"Save or save as. A dot marks unsaved changes.",L"Waqaychay utaq huk sutiyuq waqaychay. Ch’ikuqa mana waqaychasqatam rikuchin.");
    row(L"Ctrl+P",L"Revisa el PDF. Ajusta papel, orientación, márgenes, tema, enlaces y numeración. Cambia de página con las flechas.",L"Preview the PDF. Set paper size, orientation, margins, colors, links and page numbers. Use the arrows to turn pages.",L"PDFta qhaway. Raphi sayayta, churayta, kantukunata, llimp’ikunata, tinkinakunata, raphi yupayta akllay.");
    row(L"Ctrl+Tab / Ctrl+Shift+Tab",L"Pestaña siguiente o anterior. Arrástrala a otra ventana o panel.",L"Next or previous tab. Drag to another window or pane.",L"Qatiq utaq ñawpaq raphi. Huk wintanaman utaq t’aqaman aysay.");
    row(L"Ctrl+W / Alt+F4",L"Cerrar pestaña o salir.",L"Close tab or exit.",L"Raphita wichq’ay utaq lluqsiy.");
    row(L"☰",L"En Preferencias configura el autoguardado y cómo abrir archivos desde Windows.",L"Preferences controls autosave and how files open from Windows.",L"Akllanakunapi kikillan waqaychayta, Windowsmanta kichayta akllay.");
    row(L"",L"Usa **Guardar copia con imágenes** para compartir un solo archivo.",L"Use **Save copy with images** to share one file.",L"Rikch’ayniyuq kikinchata waqaychay.");
    title(L"Edición y vistas",L"Editing and views",L"Tikray, qhaway");
    row(L"Ctrl+A / X / C / V",L"Seleccionar todo, cortar, copiar o pegar. También con clic derecho.",L"Select all, cut, copy or paste. You can also right-click text.",L"Llapanta akllay, kuchuy, kikinchay, k’askachiy. Paña ñit’iywanpas.");
    row(L"Ctrl+Z / Ctrl+Y",L"Deshacer o rehacer. **Ctrl+Shift+Z** también rehace.",L"Undo or redo. **Ctrl+Shift+Z** also redoes.",L"Kutichiy. **Ctrl+Shift+Z** Yapamanta ruway.");
    row(L"Ctrl+F / F3",L"Buscar y reemplazar o ir a la próxima coincidencia.",L"Find and replace or skip to next match.",L"Maskay, tikray utaq qatiqman riy.");
    row(L"Ctrl+Shift+1, 2, 4",L"Visual, Fuente o Lectura. En Visual, pulsa el texto con formato para ver sus marcas.",L"Visual, Raw or Read. Click formatted text in Visual to see its markup.",L"Rikuy, Kikin qillqa, Ñawiriy. Rikuypi sumachasqa qillqata ñit’iy.");
    row(L"Ctrl+Shift+3",L"Dividir. **F6** Cambiar de panel. Cada lado tiene sus propias pestañas.",L"Split. **F6** Switch panes. Each side has its own tabs.",L"Rakiy. **F6** Huk t’aqaman riy. Sapa t’aqap raphinkuna kan.");
    row(L"F11 / Esc",L"Concentración o volver. **F1** Abrir esta ayuda.",L"Focus or return. **F1** Open this guide.",L"Yuyay huñuy utaq kutiy. **F1** Yanapay.");
    row(L"Base64",L"Fuente muestra las imágenes incrustadas al pie. **Copiar .md** incluye sus datos.",L"Raw shows embedded image data below the text. **Copy .md** includes it.",L"Kikin qillqapi rikch’aykunapa willaynin urapi rikukun.");
    title(L"Temas",L"Themes",L"Llimp’ikuna");
    row(L"Ctrl+Shift+T",L"Elegir tema. El sol y la luna alternan claro y oscuro.",L"Choose a theme. Sun and moon switch light and dark.",L"Rikch’ayta akllay. Inti, killa k’anchayta tutayatawan tikran.");
    row(L"☰",L"**Apariencia → Personalizar tema** para crear, editar o restablecer.",L"**Appearance → Customize theme** to create, edit or reset.",L"**Rikch’ay → Rikch’ayta tikray** Ruray, tikray, kutichiy.");
    row(L"Ctrl++ / Ctrl+-",L"Aumentar o reducir la letra. También funciona Ctrl + rueda.",L"Zoom in or out. Ctrl + wheel works too.",L"Hatunyachiy utaq huch’uyachiy. Ctrl + rueda.");
    row(L"☰",L"**Idioma** cambia la interfaz. **Ortografía** elige español de España, inglés o quechua.",L"**Language** changes the interface. **Spelling** selects Spanish (Spain), English or Quechua.",L"**Simi** tikray. **Allin qillqay** Kastilla simita, inglés simita utaq qichwata akllay.");
    row(L"",L"Si falta un diccionario, confirma su descarga. Después funciona sin conexión. Chanka es experimental.",L"Confirm a missing dictionary’s download to use it offline. Chanka is experimental.",L"Simi qullqata uraykachiy. Chanka qichwaqa yachachkanraq.");
    row(L"☰",L"**Ayuda → Buscar actualizaciones en GitHub**. La consulta diaria está activada por defecto. Puedes desactivarla en **Preferencias**.",L"**Help → Check for updates on GitHub**. Daily checks are on by default. Turn them off in **Preferences**.",L"**Yanapay → GitHubpi musuq Qillqayta maskay**. Sapa p’unchaw kikinmanta maskan. **Akllanakunapi** wañuchiyta atinki.");
    row(L"",L"Al aceptar, Qillqay descarga y verifica la actualización. Confirma el permiso de Windows para reiniciar con tus pestañas y borradores.",L"Accept to download and verify the update. Approve the Windows prompt to restart with your tabs and drafts.",L"Arí niptiyki, Qillqay musuqta uraykachin. Windowsman saqiyta quy. Pestañaykikuna, qillqasqaykikuna yapamanta kichakunqa.");
    row(L"Plugins",L"Carga solo DLL x64 de confianza. Tienen acceso a tus documentos.",L"Load only trusted x64 DLLs. They can access your documents.",L"Iñisqayki DLL x64 nisqallata yapay. Qillqaykikunata ñawiriyta atinku.");
    title(L"Modo guion",L"Script mode",L"Guion qillqay");
    row(L"Alt+G",L"Activa el modo guion en tu documento y prueba este ejemplo.",L"Turn on script mode in your document and try this example.",L"Qillqaykipi guionta kawsachiy. Kay hinata qillqay.");
    // Inline code keeps the example copyable, including localized tags.
    auto line=[&](const wchar_t* mark,const wchar_t* text){
        s+=L"`";s+=mark;s+=text;s+=L"`\n";
    };
    auto comment=[&](md::CommentType type,const wchar_t* text){
        auto prefix=std::wstring(type==md::CommentType::Alternate?L"//":L"// ")+md::commentLabel(type,uiLanguage,words)+L" ";
        line(prefix.c_str(),text);
    };
    s+=L"\n";
    line(L"# ",tx(L"El regreso",L"The Return",L"Kutiy"));
    comment(md::CommentType::Target,L"15 s");
    comment(md::CommentType::Profile,tx(L"IRENE · Viajera",L"IRENE · Traveler",L"IRENE · Puriq"));
    line(L"## INT. ",tx(L"ESTACIÓN - DÍA",L"STATION - DAY",L"ESTACIÓN - P’UNCHAW"));
    line(L"",tx(L"Irene mira el reloj.",L"Irene checks the clock.",L"Irene horata qhawan."));
    line(L"### ",L"IRENE");
    line(L"",tx(L"(en voz baja)",L"(quietly)",L"(allillamanta)"));
    line(L"",tx(L"¿Ya llegó el tren?",L"Is the train here?",L"¿Ñachu tren chayamun?"));
    comment(md::CommentType::Alternate,tx(L"¿Ya se fue el tren?",L"Did the train leave already?",L"¿Ñachu tren ripun?"));
    comment(md::CommentType::Note,tx(L"Pausa de dos segundos.",L"Pause for two seconds.",L"Iskay segundo suyay."));
    comment(md::CommentType::Revision,tx(L"Acortar la pausa.",L"Shorten the pause.",L"Suyayta pisiyachiy."));
    line(L"",tx(L"CORTE A:",L"CUT TO:",L"CORTE A:"));
    s+=L"\n";
    row(L"Enter",L"Inicia el diálogo. **Tab** completa nombres y lugares.",L"Start dialogue. **Tab** completes names and locations.",L"Rimayta qallariy. **Tab** sutikunata, kitikunata tukuchin.");
    row(words.alt.c_str(),L"**Alt+5** Escribe una variante debajo. **Alt+6** Recorre las variantes en orden.",L"**Alt+5** Type a variant below the dialogue. **Alt+6** Cycle through the lines in order.",L"**Alt+5** Urayninpi huk rimayta qillqay. **Alt+6** Rimaykunata hukmanta hukman tikray.");
    row(words.time.c_str(),L"Duración objetivo en segundos.",L"Target duration in seconds.",L"Hayka segundo kananpaq.");
    row(L"//",L"Comentarios solo en el .md.",L"Comments stay in the .md only.",L"Yuyarinakuna .md nisqallapi qhipanku.");
    row(L"",L"**Preferencias → Etiquetas de guion**. Cambia las palabras o pulsa **Restablecer** y guarda.",L"**Preferences → Script tags**. Edit the words or select **Restore defaults**, then save.",L"**Akllanakuna → Guion unanchakuna**. Simikunata tikray utaq **Kutichiy** ñit’iy. Waqaychay.");
    row(L"Ctrl+F1",L"Formatos      **Alt+9** Escenas      **Alt+0** Personajes",L"Formats      **Alt+9** Scenes      **Alt+0** Characters",L"Sumachay      **Alt+9** Escenakuna      **Alt+0** Runakuna");
    return s;
}
