//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Language/Language.h"

namespace dewmorph {

// The Spanish of Latin America, as macOS has it.
const Words &spanishWords() {
    static const Words words{
        // The welcome
        {"Choose Your Language", "Elige tu idioma"},
        {"It is that of the shell and its applications.", "Es el del escritorio y sus aplicaciones."},
        {"English", "Inglés"},
        {"Spanish", "Español"},
        {"Choose Your Keyboard", "Elige tu teclado"},
        {"It does not have to be that of the language.", "No tiene por qué ser el del idioma."},
        {"Type here to try it", "Escribe aquí para probarlo"},
        {"English (US)", "Inglés (Estados Unidos)"},
        {"English (intl., with AltGr dead keys)", "Inglés (Internacional, acentos con AltGr)"},
        {"Spanish (Latin American)", "Español (Latinoamérica)"},
        {"Portuguese (Brazil)", "Portugués (Brasil)"},
        {"Portuguese", "Portugués"},
        {"English (UK)", "Inglés (Reino Unido)"},
        {"French", "Francés"},
        {"German", "Alemán"},
        {"Italian", "Italiano"},
        {"Choose Your Look", "Elige tu aspecto"},
        {"Light, dark, or with the time of day.", "Claro, oscuro o según la hora del día."},
        {"Choose Your Wallpaper", "Elige tu fondo de pantalla"},
        {"Your own ones can go in the folder Wallpapers, in Pictures.",
         "Los tuyos pueden ir en la carpeta Wallpapers, dentro de Imágenes."},
        {"How Large Should Everything Be?", "¿De qué tamaño quieres ver todo?"},
        {"Larger text, or more space.", "Texto más grande o más espacio."},
        {"Get Your Applications", "Consigue tus aplicaciones"},
        {"Choose those that you want. They are installed while you use the computer.",
         "Elige las que quieras. Se instalan mientras usas la computadora."},
        {"You’re All Set", "Todo listo"},
        {"These are the keys to begin with. The rest is in the settings.",
         "Estos son los atajos para empezar. El resto está en los ajustes."},
        {"Search and Open Anything", "Buscar y abrir lo que sea"},
        {"Control Center", "Centro de control"},
        {"Change the Wallpaper", "Cambiar el fondo"},
        {"See All the Keys", "Ver todos los atajos"},
        {"Set Up Later", "Configurar más tarde"},
        {"Continue", "Continuar"},
        {"Start Using Dewmorph", "Empezar a usar Dewmorph"},
        {"Selected", "Seleccionado"},
        {"Back", "Atrás"},
        {"Installed", "Instalada"},
        {"1 Application", "1 aplicación"},
        {"%1 Applications", "%1 aplicaciones"},
        {", of which something is not there now", ", y alguna no está disponible ahora"},
        {"%1 to download", "%1 por descargar"},
        {"Browser", "Navegador"},
        {"Chat", "Mensajes"},
        {"Music", "Música"},
        {"Video", "Video"},
        {"Pictures", "Imágenes"},
        {"Recording", "Grabación"},
        {"Office", "Oficina"},
        {"Notes", "Notas"},
        {"Code", "Código"},
        {"Games", "Juegos"},
        {"Light", "Claro"},
        {"Dark", "Oscuro"},
        {"Auto", "Automático"},
        {"Space", "Espacio"},
        {"Shift", "Mayús"},
    };
    return words;
}

} // namespace dewmorph
