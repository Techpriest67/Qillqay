#pragma once
#include "markdown.hpp"
// UTF-16 for Win32. Keep key names identical to the accelerator dispatch table.
inline constexpr wchar_t southernQuechuaName[]=L"Urin qichwa, hukllachasqa";
inline int uiLanguage=0;
inline const wchar_t* tx(const wchar_t* es,const wchar_t* en,const wchar_t* qu){
    return uiLanguage==1?en:uiLanguage==2?qu:es;
}
inline std::wstring manual(const md::ScriptWords& words=md::defaultWords){
    std::wstring s=L"# Qillqay  ·  ";
    s+=tx(L"Guía y atajos",L"Guide and shortcuts",L"Yanapay, utqhay ñankuna");
    s+=L"\n";
    auto title=[&](const wchar_t* es,const wchar_t* en,const wchar_t* qu){s+=L"\n## ";s+=tx(es,en,qu);s+=L"\n";};
    auto row=[&](const wchar_t* key,const wchar_t* es,const wchar_t* en,const wchar_t* qu){
        if(*key){s+=L"**";s+=key;s+=L"**    ";}
        s+=tx(es,en,qu);s+=L"\n";
    };
    row(L"Ctrl+N",L"Nuevo      **Ctrl+O** Abrir      **Ctrl+F** Buscar      **Ctrl+F1** Guía rápida",L"New      **Ctrl+O** Open      **Ctrl+F** Find      **Ctrl+F1** Quick guide",L"Musuq      **Ctrl+O** Kichay      **Ctrl+F** Maskhay      **Ctrl+F1** Utqhay yanapay");
    row(tx(L"Ctrl + clic",L"Ctrl + click",L"Ctrl + clic"),L"[Imágenes](#imágenes)  ·  [Tablas](#tablas)  ·  [Enlaces](#enlaces)  ·  [Formato](#formato)  ·  [Vistas](#edición-y-vistas)  ·  [Temas](#temas)  ·  [Modo guion](#modo-guion)",L"[Images](#images)  ·  [Tables](#tables)  ·  [Links](#links)  ·  [Formatting](#formatting)  ·  [Views](#editing-and-views)  ·  [Themes](#themes)  ·  [Script mode](#script-mode)",L"[Siq’ikuna](#siqikuna)  ·  [Llikachasqakuna](#llikachasqakuna)  ·  [T’inkinakuna](#tinkinakuna)  ·  [Sumaqchay](#sumaqchay)  ·  [Qhaway](#tikray-qhaway)  ·  [Rikch’aykuna](#rikchaykuna)  ·  [Guion qillqay](#guion-qillqay)");
    title(L"Iconos de la barra",L"Toolbar icons",L"Sananpakuna");
    s+=tx(L"![Botones y funciones](barra.png)\n",L"![Buttons and actions](barra.png)\n",L"![Sananpakuna](barra.png)\n");
    row(L"+ / Ctrl+N",L"Nueva pestaña en **Visual**. La ayuda es de solo lectura.",L"New **Visual** tab. Help is read-only.",L"**Rikuypi** musuq raphi. Yanapayqa ñawinchanallapaqmi.");
    title(L"Imágenes",L"Images",L"Siq’ikuna");
    row(L"Ctrl+V",L"Pegar imagen      **Ctrl+Shift+I** Insertar desde un archivo",L"Paste image      **Ctrl+Shift+I** Insert from file",L"Siq’ita k’askachiy      **Ctrl+Shift+I** Siq’ita yapay");
    row(L"",L"`![Atardecer](lima.png)`",L"`![Sunset](lima.png)`",L"`![Inti haykuy](lima.png)`");
    s+=tx(L"![Atardecer](lima.png)\n",L"![Sunset](lima.png)\n",L"![Inti haykuy](lima.png)\n");
    row(L"",L"En Visual, arrastra una esquina. Clic derecho para elegir el ancho.",L"In Visual, drag a corner. Right-click to set the width.",L"Rikuypi k’uchunta aysay. Kinrayninta akllanapaq pañawan ñit’iy.");
    row(L"",L"**Preferencias** Imágenes dentro del .md o en carpeta. Comparte la carpeta junto al .md.",L"**Preferences** Embed images or share the image folder with the .md.",L"**Akllanakuna** Siq’ikunata .md ukhupi waqaychay. Wayaqapi kaptinqa, wayaqatapas .md nisqawan apachiy.");
    title(L"Tablas",L"Tables",L"Llikachasqakuna");
    row(L"Ctrl+A",L"Texto de la celda. Repite para seleccionar todo.",L"Select cell text. Press again for the document.",L"Tawak’uchupi qillqasqata akllay. Llapanta akllanapaq yapamanta ñit’iy.");
    row(L"Ctrl+T",L"Crear o editar tablas. **Clic derecho** Editar. **Doble clic** Seleccionar palabra.",L"Create or edit tables. **Right-click** Edit. **Double-click** Select word.",L"Llikachasqata ruray utaq tikray. **Pañawan ñit’iy** Tikray. **Iskay kutita ñit’iy** Simita akllay.");
    s+=tx(L"| Lugar | Hora | Actividad |\n|---|---:|---|\n| **Miraflores** | 07:30 | Caminata |\n| **Barranco** | 09:00 | Fotos |\n",
          L"| Place | Time | Activity |\n|---|---:|---|\n| **Miraflores** | 07:30 | Walk |\n| **Barranco** | 09:00 | Photos |\n",
          L"| K’iti | Pacha | Ruway |\n|---|---:|---|\n| **Miraflores** | 07:30 | Puriy |\n| **Barranco** | 09:00 | Siq’ikuna |\n");
    row(L"Tab / Shift+Tab",L"Avanzar o volver. **Enter** Bajar. **F2** Editar celda.",L"Next or previous cell. **Enter** Move down. **F2** Edit cell.",L"Qatiq utaq ñawpaq tawak’uchuman riy. **Enter** Urayman. **F2** Tikray.");
    row(L"Ctrl+Enter / Esc",L"Aplicar o cancelar. **Shift + rueda** Desplazar una tabla ancha.",L"Apply or cancel. **Shift + wheel** Scroll a wide table.",L"Churay utaq saqiy. **Shift + rueda** Llikachasqata waqtaman kuyuchiy.");
    row(L"",L"**Preferencias → Tablas** Ajustar texto o desplazar horizontalmente.",L"**Preferences → Tables** Wrap text or scroll sideways.",L"**Akllanakuna → Llikachasqakuna** Qillqata sinrikunapi tupachiy utaq waqtaman kuyuchiy.");
    title(L"Enlaces",L"Links",L"T’inkinakuna");
    row(L"Ctrl+K",L"Insertar enlace      **Ctrl + clic** Abrir archivo, página o sección",L"Insert link      **Ctrl + click** Open a file, page or section",L"T’inkinata yapay      **Ctrl + clic** Qillqata, raphita utaq t’aqata kichay");
    row(L"",L"`[Notas](Notas.md)`    `[Sección](guia.html#inicio)`    [Volver arriba](#qillqay-guía-y-atajos)",L"`[Notes](Notes.md)`    `[Section](guide.html#start)`    [Back to top](#qillqay-guide-and-shortcuts)",L"`[Qillqa](Notas.md)`    `[T’aqa](guia.html#inicio)`    [Qallariyman](#qillqay-yanapay-utqhay-ñankuna)");
    title(L"Formato",L"Formatting",L"Sumaqchay");
    row(L"Ctrl+V",L"Pegar web como Markdown. **Ctrl+Shift+V** Solo texto.",L"Paste web content as Markdown. **Ctrl+Shift+V** Plain text.",L"Webmanta Markdown hinata k’askachiy. **Ctrl+Shift+V** Qillqallata.");
    row(L"Ctrl+Shift+F",L"Insertar una nota al pie numerada. Repite para volver.",L"Insert a numbered footnote. Press again to return.",L"Raphipa chakinpi yupasqa qillqata yapay. Kutinapaq yapamanta ñit’iy.");
    row(L"Enter",L"Nuevo párrafo en Visual. **Shift+Enter** Salto de línea sin espacio extra.",L"New paragraph in Visual. **Shift+Enter** Line break without extra space.",L"Rikuypi musuq qillqasqa t’aqa. **Shift+Enter** Qatiq sinriman riy.");
    row(L"Ctrl+Shift+8",L"Ver u ocultar ¶ párrafos y ↵ saltos de línea en Visual.",L"Toggle ¶ paragraphs and ↵ line breaks in Visual.",L"Rikuypi ¶ t’aqakunata, ↵ sinripa tukukuyninta rikuchiy utaq pakay.");
    row(L"Ctrl+Shift+N",L"Normalizar espaciado en Visual. **Ctrl+Z** Deshacer.",L"Normalize spacing in Visual. **Ctrl+Z** Undo.",L"Rikuypi ch’usaq sinrikunata allichay. **Ctrl+Z** Kutichiy.");
    row(L"---",L"Separador horizontal en una línea propia.",L"Horizontal rule on its own line.",L"Sapallan sinripi rakina siq’i.");
    row(L"Ctrl+B / Ctrl+I",L"**Negrita** o *cursiva*",L"**Bold** or *italic*",L"**Rakhu** utaq *kinrasqa*");
    row(L"Ctrl+0 / Ctrl+1, 2, 3",L"Párrafo o título. **Ctrl+H** Alternar H2, H3 y párrafo.",L"Paragraph or heading. **Ctrl+H** Cycle H2, H3 and paragraph.",L"Qillqasqa t’aqa utaq uma suti. **Ctrl+H** H2, H3, qillqasqa t’aqa.");
    row(L"Ctrl+Alt+U",L"~~Tachar~~    **Ctrl+Shift+K** `Código`    **Ctrl+Shift+H** ==Resaltar==",L"~~Strike~~    **Ctrl+Shift+K** `Code`    **Ctrl+Shift+H** ==Highlight==",L"~~Chakay~~    **Ctrl+Shift+K** `Código`    **Ctrl+Shift+H** ==K’anchachiy==");
    row(L"Ctrl+L / Ctrl+Q",L"Viñetas o cita. **Aa** Más formatos, numeración y tareas.",L"Bullets or quote. **Aa** More formats, numbering and tasks.",L"Ch’ikukuna utaq hukpa rimasqan. **Aa** Yupasqa sinri, ruranakuna.");
    title(L"Documentos y pestañas",L"Documents and tabs",L"Qillqakuna, raphikuna");
    row(L"☰",L"**Abrir recientes** Últimos diez archivos. Borrar el historial conserva los archivos.",L"**Open recent** Last ten files. Clearing history keeps the files.",L"**Qhipa qillqakunata kichay** Qhipa chunka qillqa. **Sinrita pichay** nisqawanpas qillqaykikunaqa qhipanmi.");
    row(L"Ctrl+S / Ctrl+Shift+S",L"Guardar o guardar como. El punto indica cambios pendientes.",L"Save or save as. A dot marks unsaved changes.",L"Waqaychay utaq huk sutiwan waqaychay. Ch’ikuqa mana waqaychasqatam rikuchin.");
    row(L"☰ → HTML",L"Guardar el texto, las imágenes y el tema en un archivo.",L"Save text, images and theme in one file.",L"Qillqata, siq’ikunata, rikch’aytapas huk qillqallapi waqaychay.");
    row(L"Ctrl+P",L"Vista previa y exportación a PDF. Ajusta márgenes, tema y numeración.",L"Preview and export PDF. Adjust margins, theme and page numbers.",L"PDFta qhaway, lluqsichiy. Patakunata, rikch’ayta, raphikunapa yupayninta akllay.");
    row(L"Ctrl+Tab / Ctrl+Shift+Tab",L"Pestaña siguiente o anterior. Arrástrala a otra ventana o panel.",L"Next or previous tab. Drag to another window or pane.",L"Qatiq utaq ñawpaq raphi. Huk t’uquman utaq t’aqaman aysay.");
    row(L"Ctrl+W / Alt+F4",L"Cerrar pestaña o salir.",L"Close tab or exit.",L"Raphita wichq’ay utaq lluqsiy.");
    row(L"☰",L"**Preferencias** Autoguardado y apertura de archivos.",L"**Preferences** Autosave and file opening.",L"**Akllanakuna** Kikillan waqaychay, qillqakunata kichay.");
    row(L"",L"Usa **Guardar copia con imágenes** para compartir un solo archivo.",L"Use **Save copy with images** to share one file.",L"Huk qillqallata apachinapaq **Siq’ikunawan kikinchasqata waqaychay** nisqata akllay.");
    title(L"Edición y vistas",L"Editing and views",L"Tikray, qhaway");
    row(L"Ctrl+A / X / C / V",L"Seleccionar todo, cortar, copiar o pegar. También con clic derecho.",L"Select all, cut, copy or paste. You can also right-click text.",L"Llapanta akllay, kuchuy, kikinchay utaq k’askachiy. Pañawanpas ñit’iyta atinki.");
    row(L"Ctrl+Z / Ctrl+Y",L"Deshacer o rehacer. **Ctrl+Shift+Z** también rehace.",L"Undo or redo. **Ctrl+Shift+Z** also redoes.",L"Kutichiy utaq rurapay. **Ctrl+Shift+Z** Rurapay.");
    row(L"Ctrl+F / F3",L"Buscar y reemplazar o ir a la próxima coincidencia.",L"Find and replace or skip to next match.",L"Maskhay, tikray utaq qatiqman riy.");
    row(L"Ctrl+Shift+1, 2, 4",L"Visual, Fuente o Lectura. En Visual, pulsa el texto con formato para ver sus marcas.",L"Visual, Raw or Read. Click formatted text in Visual to see its markup.",L"Rikuy, Kikin qillqa, Ñawinchay. Rikuypi unanchakunata qhawanapaq sumaqchasqa qillqata ñit’iy.");
    row(L"Ctrl+Shift+3",L"Dividir la vista. **F6** Cambiar de panel.",L"Split view. **F6** Switch panes.",L"Rakiy. **F6** Huk t’aqaman riy.");
    row(L"F11 / Esc",L"Ocultar o mostrar las barras.",L"Hide or show toolbars.",L"Sananpakunata pakay utaq rikuchiy.");
    row(L"Base64",L"Fuente muestra las imágenes incrustadas al pie. **Copiar .md** incluye sus datos.",L"Raw shows embedded image data below the text. **Copy .md** includes it.",L"Kikin qillqapi siq’ikunapa willaynin qillqapa uranpi rikukun. **.md kikinchay** nisqawan chaypas kikinchakun.");
    title(L"Temas",L"Themes",L"Rikch’aykuna");
    row(L"Ctrl+Shift+T",L"Elegir tema. **Tawantinsuyu Oscuro** es el predeterminado.",L"Choose a theme. **Tawantinsuyu Dark** is the default.",L"Rikch’ayta akllay. **Tawantinsuyu Tuta** ñawpaqmanta akllasqam.");
    row(L"",L"El sol y la luna alternan tus últimos temas claro y oscuro.",L"The sun and moon switch between your last light and dark themes.",L"Intiwan killawan k’anchaymanta tutaman, tutamanta k’anchayman tikray.");
    row(L"☰",L"**Apariencia → Personalizar tema** para crear, editar o restablecer.",L"**Appearance → Customize theme** to create, edit or reset.",L"**Rikch’ay → Rikch’ayta tikray** Ruray, tikray, kutichiy.");
    row(L"Ctrl++ / Ctrl+-",L"Zoom con **Ctrl + rueda** o las lupas. Clic en el porcentaje para volver al 100 %.",L"Zoom with **Ctrl + wheel** or the magnifiers. Click the percentage for 100%.",L"**Ctrl + rueda** Hatunyachiy utaq huch’uyyachiy. 100 % kaqman kutinapaq yupayta ñit’iy.");
    title(L"Idioma y ortografía",L"Language and spelling",L"Simi, allin qillqay");
    row(L"☰",L"**Idioma** cambia la interfaz. **Ortografía** elige el diccionario.",L"**Language** changes the interface. **Spelling** selects the dictionary.",L"**Simi → Urin qichwa, hukllachasqa**. **Allin qillqay** nisqapi simi qullqata sapaqta akllay.");
    row(L"",L"Clic derecho en una palabra subrayada para corregirla o añadirla al diccionario.",L"Right-click an underlined word to correct it or add it to your dictionary.",L"Urayninpi siq’isqa simita pañawan ñit’iy. Allichay utaq simi qullqaykiman yapay.");
    row(L"",L"Descarga el diccionario una vez y úsalo sin conexión. Chanka es experimental.",L"Download a dictionary once to use it offline. Chanka is experimental.",L"Simi qullqata huk kutilla uraykachiy. Internet mana kaptinpas llamk’anmi. Chanka qichwaqa mallinapaqraqmi.");
    title(L"Actualizaciones y plugins",L"Updates and plugins",L"Musuqchay, yapakuna");
    row(L"☰",L"**Ayuda → Buscar actualizaciones en GitHub**. Consulta diaria en **Preferencias**.",L"**Help → Check for updates on GitHub**. Manage daily checks in **Preferences**.",L"**Yanapay → GitHubpi musuq Qillqayta maskhay**. **Akllanakunapi** sapa p’unchaw maskhayta tikray.");
    row(L"",L"Acepta el aviso de Windows para actualizar y recuperar tus pestañas y borradores.",L"Approve the Windows prompt to update and reopen your tabs and drafts.",L"Windows nisqaman saqiyta quy. Raphiykikuna, qillqasqaykikuna yapamanta kichakunqa.");
    row(L"Plugins",L"**Cargar plugin local** Solo DLL x64 de confianza. Pueden leer tus archivos.",L"**Load local plugin** Use trusted x64 DLLs only. They can read your files.",L"**Kaypi yapata kichay** Iñisqayki x64 DLL nisqallata kichay. Qillqaykikunata ñawinchayta atinku.");
    title(L"Modo guion",L"Script mode",L"Guion qillqay");
    row(L"Alt+G",L"Activar o desactivar el modo guion en este documento.",L"Toggle script mode for this document.",L"Kay qillqapi guionta qallariy utaq tukuy.");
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
    line(L"## INT. ",tx(L"ESTACIÓN - DÍA",L"STATION - DAY",L"TREN SAYANA - P’UNCHAW"));
    line(L"",tx(L"Irene mira el reloj.",L"Irene checks the clock.",L"Irene pacha tupunata qhawan."));
    line(L"### ",L"IRENE");
    line(L"",tx(L"(en voz baja)",L"(quietly)",L"(pisi kunkawan)"));
    line(L"",tx(L"¿Ya llegó el tren?",L"Is the train here?",L"¿Ñachu tren chayamun?"));
    comment(md::CommentType::Alternate,tx(L"¿Ya se fue el tren?",L"Did the train leave already?",L"¿Ñachu tren ripun?"));
    comment(md::CommentType::Note,tx(L"Pausa de dos segundos.",L"Pause for two seconds.",L"Iskay segundo suyay."));
    comment(md::CommentType::Revision,tx(L"Acortar la pausa.",L"Shorten the pause.",L"Suyayta pisiyachiy."));
    line(L"",tx(L"CORTE A:",L"CUT TO:",L"TIKRAY:"));
    s+=L"\n";
    row(L"Enter",L"Inicia el diálogo. **Tab** completa nombres y lugares.",L"Start dialogue. **Tab** completes names and locations.",L"Rimayta qallariy. **Tab** Runakunapa, k’itikunapa sutinta hunt’achin.");
    row(words.alt.c_str(),L"**Alt+5** Escribe una variante debajo. **Alt+6** Recorre las variantes en orden.",L"**Alt+5** Type a variant below the dialogue. **Alt+6** Cycle through the lines in order.",L"**Alt+5** Rimaypa uranpi huk rimayta qillqay. **Alt+6** Rimaykunata ñiqinpi tikray.");
    row(words.time.c_str(),L"Duración objetivo en segundos.",L"Target duration in seconds.",L"Hayk’a segundo kananpaq.");
    row(L"//",L"Comentarios. Para imprimirlos, **Ctrl+P → Incluir comentarios**.",L"Comments. To print them, use **Ctrl+P → Include comments**.",L"Yuyarinakuna. **Ctrl+P → Yuyarinakunata yapay**.");
    row(L"",L"**Preferencias → Etiquetas de guion** Personalizar o restablecer.",L"**Preferences → Script tags** Customize or restore defaults.",L"**Akllanakuna → Guion unanchakuna** Tikray utaq kutichiy.");
    row(L"Ctrl+F1",L"Formatos      **Alt+9** Escenas      **Alt+0** Personajes",L"Formats      **Alt+9** Scenes      **Alt+0** Characters",L"Sumaqchay      **Alt+9** Escenakuna      **Alt+0** Runakuna");
    return s;
}
