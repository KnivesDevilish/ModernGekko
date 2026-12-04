#pragma once

// The launcher's interface languages. Texts are written in English in the
// code, as Tr("...") or, when they are defined elsewhere, MODERNGEKKO_UI_TEXT
// ("...") (ui_text.hpp). Tr() looks the English text up in the active
// language's table and falls back to the English text itself.
//
// To change or add a translation, edit SPANISH_TEXTS and JAPANESE_TEXTS below;
// the English side must match the code exactly, escapes included.
// tests/launcher_text_test.cpp fails when a text in the code has no
// translation in either language, when a translation is no longer used, or
// when the %s / %d placeholders of the two sides differ.
//
// The Japanese texts need their characters in the embedded Japanese font:
// after changing them, run tools/make_launcher_cjk_font.py (it reads them
// from this file) to rebuild tools/launcher_cjk_font.inc.

#include "ui_text.hpp"

#include <atomic>
#include <cstddef>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <string_view>
#include <unordered_map>

namespace moderngekko::frontend
{
enum class Language
{
  English,
  Spanish,
  Japanese,
};

struct Translation
{
  const char* english;
  const char* translated;
};

// clang-format off
inline constexpr Translation SPANISH_TEXTS[] = {
    // Top bar, sidebar and footer
    {"PLAY", "JUGAR"},
    {"Picture & sound", "Imagen y sonido"},
    {"What's new", "Novedades"},
    {"What's new?", "Novedades"},
    {"Netplay", "Netplay"},
    {"Close", "Cerrar"},
    {"Settings", "Ajustes"},
    {"Controls", "Controles"},
    {"Game Files", "Archivos del juego"},
    {"Credits", "Créditos"},
    {"LANGUAGE", "IDIOMA"},
    {"Off", "Apagada"},
    {"System (%s)", "Sistema (%s)"},
    {"Controller: %s", "Mando: %s"},

    // PLAY page
    {"GAME READY \xC2\xB7 %s", "JUEGO LISTO · %s"},
    {"Start from savestate", "Empezar desde un estado guardado"},
    {"Normal boot", "Inicio normal"},
    {"Latest - %s", "Más reciente - %s"},
    {"Savestates are available for solo play only.",
     "Los estados guardados solo se pueden usar jugando en solitario."},
    {"Host Netplay", "Crear Netplay"},
    {"Join Netplay", "Unirse a Netplay"},
    {"Host a session", "Crear una sesión"},
    {"Join a session", "Unirse a una sesión"},
    {"INVITE CODE", "CÓDIGO DE INVITACIÓN"},
    {"DIRECT IP", "IP DIRECTA"},
    {"When the room opens you get a code. Your friends type it in Join Netplay, and nobody sees "
     "your IP.",
     "Al crear la sala recibirás un código. Tus amigos lo escriben en Unirse a Netplay y nadie ve "
     "tu IP."},
    {"Type the code the host gave you.", "Escribe el código que te pasó el anfitrión."},
    {"Other players connect to this computer's address and UDP port. For the same network or "
     "Tailscale.",
     "Los demás jugadores se conectan a la dirección y al puerto UDP de este equipo. Para la misma "
     "red o Tailscale."},
    {"Enter the address and UDP port of the player who hosts. For the same network or Tailscale.",
     "Escribe la dirección y el puerto UDP del jugador anfitrión. Para la misma red o Tailscale."},
    {"Careful: an IP address identifies your connection. Don't show it on stream or share it in "
     "public.",
     "Cuidado: una IP identifica tu conexión. No la muestres en directo ni la compartas en "
     "público."},
    {"Invite code", "Código de invitación"},
    {"Invite codes", "Códigos de invitación"},
    {"Dolphin's public server (stun.dolphin-emu.org)",
     "Servidor público de Dolphin (stun.dolphin-emu.org)"},
    {"An invite code has 8 characters (numbers and letters a-f).",
     "El código tiene 8 caracteres (números y letras a-f)."},
    {"Every player needs the same Sonic Riders: Source release and game files. Everyone plays "
     "with the host's CPU core.",
     "Todos necesitan la misma versión de Sonic Riders: Source y los mismos archivos del juego. "
     "Todos juegan "
     "con el núcleo de CPU del anfitrión."},
    {"Nickname", "Apodo"},
    {"Host / IP", "Anfitrión / IP"},
    {"UDP port", "Puerto UDP"},
    {"Automatic input buffer", "Búfer de entrada automático"},
    {"Buffer frames", "Frames de búfer"},
    {"Host", "Crear"},
    {"Join", "Unirse"},
    {"Cancel", "Cancelar"},
    {"GAME NOT INSTALLED", "JUEGO NO INSTALADO"},
    {"No extracted game is configured yet.", "Todavía no hay un juego extraído configurado."},
    {"Open Game Files to select and extract your game.",
     "Abre Archivos del juego para elegir y extraer tu juego."},
    {"Go to Game Files", "Ir a Archivos del juego"},

    // PLAY page summary cards
    {"TIME PLAYED", "TIEMPO JUGADO"},
    {"CONTROLS", "CONTROLES"},
    {"DISPLAY", "PANTALLA"},
    {"MODS", "MODS"},
    {"Not played yet", "Sin jugar aún"},
    {"Under a minute", "Menos de 1 min"},
    {"Keyboard only", "Solo teclado"},
    {"Keyboard", "Teclado"},
    {"Not detected", "No detectado"},
    {"Your controller isn't connected; the keyboard still works.\nOpen Controls",
     "Tu mando no está conectado; el teclado sigue funcionando.\nAbrir Controles"},
    {"Open Controls", "Abrir Controles"},
    {"Open Settings", "Abrir Ajustes"},
    {"PATCH NOTES", "NOTAS DEL PARCHE"},
    {"%s \xC2\xB7 Fullscreen", "%s · Pantalla completa"},
    {"%s \xC2\xB7 Window", "%s · Ventana"},
    {"%s \xC2\xB7 Full", "%s · Completa"},
    {"%s \xC2\xB7 Win", "%s · Vent."},
    {"None", "Ninguno"},
    {"Mods go in %s", "Los mods van en %s"},

    // Settings page
    {"CPU CORE", "NÚCLEO DE CPU"},
    {"JIT64 (recommended)", "JIT64 (recomendado)"},
    {"StaticRecomp (experimental)", "StaticRecomp (experimental)"},
    {"JIT64 is the validated full-speed mode. StaticRecomp runs the recompiled game code and is "
     "still being optimized.",
     "JIT64 es el modo validado a velocidad completa. StaticRecomp ejecuta el código recompilado "
     "del juego y todavía se está optimizando."},
    {"Netplay: everyone plays with the host's CPU core.",
     "Netplay: todos juegan con el núcleo de CPU del anfitrión."},
    {"MODERNGEKKO_STATICRECOMP=%s is set in the environment and overrides this setting.",
     "MODERNGEKKO_STATICRECOMP=%s está definido en el entorno y tiene prioridad sobre este "
     "ajuste."},
    {"GRAPHICS", "GRÁFICOS"},
    {"Graphics backend", "Motor gráfico"},
    {"Internal resolution", "Resolución interna"},
    {"Aspect ratio", "Relación de aspecto"},
    {"16:9 (Widescreen)", "16:9 (Panorámica)"},
    {"Custom (experimental)", "Personalizada (experimental)"},
    {"The shape you choose, such as 16:10, 21:9 or 32:9. The race keeps its proportions; menus "
     "and the HUD may look stretched.",
     "La forma que elijas, como 16:10, 21:9 o 32:9. La carrera mantiene sus proporciones; los "
     "menús y el HUD pueden verse estirados."},
    {"Shape", "Forma"},
    {"In a window of another shape, bars fill the rest. In fullscreen, choose your screen's "
     "shape.",
     "En una ventana de otra forma, unas barras llenan el resto. En pantalla completa, elige la "
     "forma de tu pantalla."},
    {"Use whole numbers up to 100, from 1:1 to 6:1 (as wide as it is tall, up to six times "
     "wider). The game keeps the last shape that was right.",
     "Usa números enteros hasta 100, de 1:1 a 6:1 (tan ancha como alta, hasta seis veces más "
     "ancha). El juego conserva la última forma correcta."},
    {"The game draws in widescreen, stretched to fill the window whatever its shape. A game made "
     "for 4:3 is stretched too. Best for most screens.",
     "El juego se dibuja en panorámico, estirado para llenar la ventana tenga la forma que tenga. "
     "Un juego hecho para 4:3 también se estira. Lo mejor para la mayoría de pantallas."},
    {"The game's 4:3 picture, stretched to fill the window.",
     "La imagen 4:3 del juego, estirada para llenar la ventana."},
    {"Netplay: the host's 16:9 or 4:3 choice applies to every player.",
     "Netplay: la elección 16:9 o 4:3 del anfitrión se aplica a todos."},
    {"4:3 borders", "Bordes en 4:3"},
    {"Random", "Aleatorio"},
    {"The 4:3 picture fills the window, as it is.", "La imagen 4:3 llena la ventana, tal cual."},
    {"One picked at random each time the game opens.",
     "Uno elegido al azar cada vez que se abre el juego."},
    {"With a border, the 4:3 picture keeps its shape and the moving border fills the sides. In "
     "Netplay too, only you see your choice.",
     "Con un borde, la imagen 4:3 conserva su forma y el borde animado llena los lados. También "
     "en Netplay, solo tú ves tu elección."},
    {"Start in fullscreen", "Iniciar en pantalla completa"},
    {"The game fills the screen, and so do its loading screen and the Netplay lobby.",
     "El juego ocupa toda la pantalla, y también su pantalla de carga y el lobby de Netplay."},
    {"VSync", "VSync"},
    {"The picture waits for your screen's refresh, so no line cuts across it (tearing). The "
     "controls answer a little later. The game runs at its 60 FPS either way.",
     "La imagen espera al refresco de tu pantalla, así ninguna línea la corta (tearing). Los "
     "controles responden un poco más tarde. El juego va a sus 60 FPS igualmente."},
    {"FPS counter", "Contador de FPS"},
    {"Hidden", "Oculto"},
    {"Top left", "Arriba a la izquierda"},
    {"Top right", "Arriba a la derecha"},
    {"Bottom left", "Abajo a la izquierda"},
    {"Bottom right", "Abajo a la derecha"},
    {"Frames per second and milliseconds per frame, small in a corner. It costs the game next to nothing.",
     "Los fotogramas por segundo y los milisegundos por fotograma, en pequeño en una esquina. Al juego casi no le cuesta nada."},

    // Credits page
    {"Sonic Riders: Source is an independent fan project. It is not affiliated with or endorsed "
     "by SEGA.",
     "Sonic Riders: Source es un proyecto independiente hecho por fans. No está afiliado ni "
     "respaldado por "
     "SEGA."},
    {"CREATED BY", "CREADO POR"},
    {"With the contributors and testers of Sonic Riders: Source, for research, development and "
     "testing.",
     "Con los colaboradores y testers de Sonic Riders: Source, en investigación, desarrollo y "
     "pruebas."},
    {"BUILT ON", "BASADO EN"},
    {"Static recompilation framework", "Framework de recompilación estática"},
    {"Runtime for GameCube/Wii recomps, by Hyperway",
     "Runtime para recomps de GameCube/Wii, de Hyperway"},
    {"Recomp template", "Plantilla de recomp"},
    {"Literally God / MrPoloGit, who also added macOS support",
     "Literally God / MrPoloGit, que también añadió soporte para macOS"},
    {"The Dolphin Team and its contributors", "El equipo de Dolphin y sus colaboradores"},
    {"LICENSES", "LICENCIAS"},
    {"GNU GPL v2 or later", "GNU GPL v2 o posterior"},
    {"zlib License", "Licencia zlib"},
    {"MIT License", "Licencia MIT"},
    {"Sonic Riders: Zero Gravity and its characters are trademarks of SEGA. Play with your own "
     "legally obtained copy of the game.",
     "Sonic Riders: Zero Gravity y sus personajes son marcas de SEGA. Juega con tu propia copia "
     "del juego obtenida legalmente."},
    {"Sonic Riders, Sonic Riders: Zero Gravity and their characters are trademarks of SEGA. Play "
     "with your own legally obtained copies of the games.",
     "Sonic Riders, Sonic Riders: Zero Gravity y sus personajes son marcas de SEGA. Juega con tus "
     "propias copias de los juegos obtenidas legalmente."},
    {"Opened in your browser and copied to the clipboard",
     "Abierto en tu navegador y copiado al portapapeles"},

    // Check for updates: the Credits page's VERSION panel and the top bar
    {"VERSION", "VERSIÓN"},
    {"Version %s", "Versión %s"},
    {"Check for updates", "Buscar actualizaciones"},
    {"Looking on GitHub...", "Buscando en GitHub..."},
    {"You have the latest version.", "Tienes la versión más reciente."},
    {"A new version is available: %s", "Hay una versión nueva: %s"},
    {"Open the download page", "Abrir la página de descarga"},
    {"No version has been published on GitHub yet.",
     "Todavía no hay versiones publicadas en GitHub."},
    {"Couldn't check. Check your internet connection.",
     "No se pudo comprobar. Revisa tu conexión a internet."},
    {"Check for updates when the launcher opens", "Buscar actualizaciones al abrir el launcher"},
    {"NEW VERSION \xC2\xB7 %s", "NUEVA VERSIÓN · %s"},

    // Controls page
    {"CONNECTED", "CONECTADO"},
    {"KEYBOARD ONLY", "SOLO TECLADO"},
    {"NOT DETECTED", "NO DETECTADO"},
    {"No SDL gamepad detected", "No se detectó ningún mando SDL"},
    {"%s is created the first time you play.", "%s se crea la primera vez que juegas."},
    {"1 GameCube controller mapped", "1 mando de GameCube configurado"},
    {"1 sideways Wii Remote mapped", "1 Wii Remote horizontal configurado"},
    {"%s now uses %s with the same buttons", "%s ahora usa %s con los mismos botones"},
    {"Keyboard only. A controller you connect is added to the same profile.",
     "Solo teclado. Si conectas un mando, se añade al mismo perfil."},
    {"Using existing %s", "Usando el %s existente"},
    {"%s has no configured controller device", "%s no tiene ningún mando configurado"},
    {"Connect an SDL-compatible controller before playing",
     "Conecta un mando compatible con SDL antes de jugar"},

    // Controls page: the buttons and their drawings
    {"Controller", "Mando"},
    {"edited by hand", "editado a mano"},
    {"not set", "sin asignar"},
    {"KEYBOARD", "TECLADO"},
    {"BUTTONS", "BOTONES"},
    {"KEYS", "TECLAS"},
    {"CHANGE", "CAMBIAR"},
    {"CANCEL", "CANCELAR"},
    {"RESET TO DEFAULT", "VALORES POR DEFECTO"},
    {"PRESS AGAIN TO RESET", "PULSA OTRA VEZ PARA CONFIRMAR"},
    {"Press the new button... (%d)", "Pulsa el botón nuevo... (%d)"},
    {"Press the new key...", "Pulsa la tecla nueva..."},
    {"%s can't be used. Press another key.", "%s no se puede usar. Pulsa otra tecla."},
    {"Choose a row to change its button. Pressed buttons light up.",
     "Elige una fila para cambiar su botón. Los botones que pulses se iluminan."},
    {"Choose a row to change its key. Pressed keys light up.",
     "Elige una fila para cambiar su tecla. Las teclas que pulses se iluminan."},
    {"MOVEMENT", "MOVIMIENTO"},
    {"C-STICK", "STICK C"},
    {"D-PAD", "CRUCETA"},
    {"C-stick up", "Stick C arriba"},
    {"C-stick down", "Stick C abajo"},
    {"C-stick left", "Stick C a la izquierda"},
    {"C-stick right", "Stick C a la derecha"},
    {"Stick up", "Stick arriba"},
    {"Stick down", "Stick abajo"},
    {"Stick left", "Stick a la izquierda"},
    {"Stick right", "Stick a la derecha"},
    {"Connect the controller to change its buttons.", "Conecta el mando para cambiar sus botones."},
    {"%s now answers to %s", "%s ahora va en %s"},
    {"%s and %s swapped", "%s y %s intercambiados"},
    {"Buttons back to default", "Botones restablecidos"},
    {"Stick", "Stick"},
    {"Menu", "Menú"},
    {"D-Pad", "Cruceta"},
    {"Shake", "Agitar"},
    {"L trigger", "Gatillo L"},
    {"R trigger", "Gatillo R"},
    {"Left stick left", "Stick izquierdo a la izquierda"},
    {"Left stick right", "Stick izquierdo a la derecha"},
    {"Left stick up", "Stick izquierdo arriba"},
    {"Left stick down", "Stick izquierdo abajo"},
    {"Right stick left", "Stick derecho a la izquierda"},
    {"Right stick right", "Stick derecho a la derecha"},
    {"Right stick up", "Stick derecho arriba"},
    {"Right stick down", "Stick derecho abajo"},
    {"Cross", "Equis"},
    {"Circle", "Círculo"},
    {"Square", "Cuadrado"},
    {"Triangle", "Triángulo"},
    {"South button", "Botón sur"},
    {"East button", "Botón este"},
    {"West button", "Botón oeste"},
    {"North button", "Botón norte"},
    {"Back", "Atrás"},
    {"L stick press", "Pulsar stick L"},
    {"R stick press", "Pulsar stick R"},
    {"L shoulder", "Bumper L"},
    {"R shoulder", "Bumper R"},
    {"D-pad up", "Cruceta arriba"},
    {"D-pad down", "Cruceta abajo"},
    {"D-pad left", "Cruceta izquierda"},
    {"D-pad right", "Cruceta derecha"},
    {"Arrow keys", "Flechas"},
    {"D-pad", "Cruceta"},
    {"Left stick", "Stick izquierdo"},
    {"Right stick", "Stick derecho"},

    // Game Files page and disc extraction
    {"Use your own copy of the game as an ISO, WBFS or RVZ image. It is extracted once and "
     "reused afterwards.",
     "Usa tu propia copia del juego como imagen ISO, WBFS o RVZ. Se extrae una vez y se "
     "reutiliza después."},
    {"INSTALLED GAME", "JUEGO INSTALADO"},
    {"NOT INSTALLED", "NO INSTALADO"},
    {"Select a disc image below and extract it.", "Elige una imagen de disco abajo y extráela."},
    // A build with more than one game
    {"INSTALLED GAMES", "JUEGOS INSTALADOS"},
    {"NOT INSTALLED \xC2\xB7 %s", "NO INSTALADO · %s"},
    {"Select its disc image below and extract it.", "Elige su imagen de disco abajo y extráela."},
    {"Choose your game", "Elige tu juego"},
    {"Not installed: extract it in Game Files.", "No instalado: extráelo en Archivos del juego."},
    {"Game", "Juego"},
    {"Everyone chooses the same game as the host.", "Todos eligen el mismo juego que el anfitrión."},
    // The game selection screen
    {"SELECT YOUR GAME", "ELIGE TU JUEGO"},
    {"LAUNCH", "LANZAR"},
    {"Switch", "Cambiar"},
    {"Choose", "Elegir"},
    {"DISC IMAGE", "IMAGEN DE DISCO"},
    {"No ISO, WBFS, or RVZ selected", "No has elegido ningún ISO, WBFS o RVZ"},
    {"Browse for ISO / WBFS / RVZ", "Buscar ISO / WBFS / RVZ"},
    {"Disc images", "Imágenes de disco"},
    {"Extract Game", "Extraer juego"},
    {"Opening %s", "Abriendo %s"},
    {"Preparing the disc", "Preparando el disco"},
    {"can't start the disc preparer: %s", "no se pudo iniciar el preparador del disco: %s"},
    {"Preparing the disc failed", "falló la preparación del disco"},
    {"this disc is not the pinned patched release",
     "este disco no es la versión parcheada esperada"},
    {"Image rejected: the selected file is not a valid disc image.",
     "Imagen rechazada: el archivo elegido no es una imagen de disco válida."},
    {"Image rejected: the prepared disc image could not be opened.",
     "Imagen rechazada: no se pudo abrir la imagen de disco preparada."},
    {"The game's files could not be read from the disc image.",
     "No se pudieron leer los archivos del juego en la imagen de disco."},
    {"the selected image has an invalid disc ID",
     "la imagen elegida tiene un ID de disco no válido"},
    {"this frontend requires disc ID %s; selected %s",
     "este programa necesita el disco con ID %s; el elegido es %s"},
    {"existing extraction patching failed: %s", "falló el parche de la extracción existente: %s"},
    {"Using existing extraction", "Usando la extracción existente"},
    {"can't create extraction directory: %s", "no se pudo crear la carpeta de extracción: %s"},
    {"Extracting system data", "Extrayendo datos del sistema"},
    {"The disc's system data could not be extracted.",
     "No se pudieron extraer los datos del sistema del disco."},
    {"Extracting game files", "Extrayendo archivos del juego"},
    {"Extracting %s", "Extrayendo %s"},
    {"extracted DOL patching failed: %s", "falló el parche del DOL extraído: %s"},
    {"extracted game validation failed: %s", "la comprobación del juego extraído falló: %s"},
    {"can't publish extracted game: %s", "no se pudo guardar el juego extraído: %s"},
    {"Extraction complete", "Extracción completada"},
    {"expected disc ID %s, found %s", "se esperaba el disco con ID %s y se encontró %s"},
    {"main DOL does not match the pinned release",
     "el DOL principal no coincide con la versión esperada"},
    {"_Main.rel does not match the pinned release",
     "_Main.rel no coincide con la versión esperada"},
    {"game assets do not match the pinned release",
     "los archivos del juego no coinciden con la versión esperada"},

    // Starting the game
    {"Launch failed", "No se pudo iniciar"},
    {"Could not start %s: %s", "No se pudo iniciar %s: %s"},
    {"The game process could not be monitored: %s", "No se pudo vigilar el proceso del juego: %s"},
    {"The host is running an incompatible netplay build. Both players must use the same "
     "release.",
     "El anfitrión usa una versión de Netplay incompatible. Los dos jugadores deben usar la "
     "misma versión."},
    {"The extracted game, the mods turned on or the recomp module don't match the host's. Every "
     "player needs the same game revision, release and mods.",
     "El juego extraído, los mods activados o el módulo recompilado no coinciden con los del "
     "anfitrión. Todos los jugadores necesitan la misma revisión del juego, la misma versión y "
     "los mismos mods."},
    {"All four controller slots are already occupied.",
     "Los cuatro puestos de mando ya están ocupados."},
    {"The host has already started the game.", "El anfitrión ya empezó la partida."},
    {"The room is full: it holds 8 people.", "La sala está llena: caben 8 personas."},
    {"The nickname was rejected by the host.", "El anfitrión rechazó el apodo."},
    {"No room has that invite code. Check that it is typed right and that the host's room is "
     "still open.",
     "No hay ninguna sala con ese código de invitación. Revisa que esté bien escrito y que la "
     "sala del anfitrión siga abierta."},
    {"The room exists, but the host's computer did not answer. The host can close the room, "
     "open it again and share the new code.",
     "La sala existe, pero el equipo del anfitrión no respondió. El anfitrión puede cerrar la "
     "sala, abrirla otra vez y compartir el código nuevo."},
    {"The room exists, but your two connections could not reach each other. Some internet "
     "providers and mobile data don't allow it. Try with the other player hosting. In the "
     "same house, use Direct IP with the At home address.",
     "La sala existe, pero sus dos conexiones no lograron comunicarse. Algunas compañías de "
     "internet y los datos móviles no lo permiten. Prueben con el otro jugador como "
     "anfitrión. En la misma casa, usen IP directa con la dirección En casa."},
    {"The invite server did not answer. Check your internet connection and try again.",
     "El servidor de invitaciones no respondió. Revisa tu conexión a internet y vuelve a "
     "intentarlo."},
    {"Could not reach the host. Check the address and the UDP port. If they are right, the "
     "host's firewall or router is blocking the game (on Windows, the host can allow it in "
     "Host Netplay), or try an invite code.",
     "No se pudo contactar con el anfitrión. Revisa la dirección y el puerto UDP. Si están "
     "bien, el firewall o el router del anfitrión está bloqueando el juego (en Windows, el "
     "anfitrión puede permitirlo en Crear Netplay), o prueben con un código de invitación."},
    {"If your friends can't connect, the Windows firewall may be blocking the game. Windows asks "
     "for permission to change it.",
     "Si tus amigos no pueden conectarse, puede que el firewall de Windows esté bloqueando el "
     "juego. Windows pide permiso para cambiarlo."},
    {"Allow the game in the Windows firewall", "Permitir el juego en el firewall de Windows"},
    {"Waiting for Windows...", "Esperando a Windows..."},
    {"Done: Windows lets Netplay connections in.",
     "Listo: Windows deja entrar las conexiones de Netplay."},
    {"Windows did not get permission: nothing changed.",
     "Windows no recibió permiso: no se cambió nada."},
    {"Windows could not change its firewall. The README says how to allow the game by hand.",
     "Windows no pudo cambiar su firewall. El README explica cómo permitir el juego a mano."},
    {"If your friends can't connect, your firewall may be blocking UDP port %d: the README says "
     "how to open it.",
     "Si tus amigos no pueden conectarse, puede que tu firewall esté bloqueando el puerto UDP "
     "%d: el README explica cómo abrirlo."},
    {"Could not create the netplay session. Check the UDP port and firewall settings.",
     "No se pudo crear la sesión de Netplay. Revisa el puerto UDP y el firewall."},
    {"The game process exited with code %d.", "El proceso del juego terminó con el código %d."},
    {"The graphics backend (%s) could not start: your graphics card or its driver may not "
     "support it. Choose another one in Settings, under GRAPHICS, and press PLAY again.",
     "No se pudo iniciar el motor gráfico (%s): puede que tu tarjeta gráfica o su driver no lo "
     "soporten. Elige otro en Ajustes, en GRÁFICOS, y pulsa JUGAR otra vez."},
    {"On Windows, Direct3D 11 works on almost every PC.",
     "En Windows, Direct3D 11 funciona en casi cualquier PC."},
    {"Could not join", "No se pudo entrar a la sala"},
    {"Open the log folder", "Abrir la carpeta del registro"},
    {"OK", "Aceptar"},
    {"Developed by %s", "Desarrollado por %s"},
    {"PRESS ANY BUTTON", "PULSA UN BOTÓN"},
    {"PREPARING RESOURCES", "PREPARANDO RECURSOS"},
    {"NOW PLAYING", "REPRODUCIENDO"},
    {"CHAT", "CHAT"},
    {"No messages yet.", "Aún no hay mensajes."},
    {"SEND", "ENVIAR"},
    {"Write a message", "Escribe un mensaje"},
    {"You", "Tú"},
    {"SPECIAL THANKS", "AGRADECIMIENTOS ESPECIALES"},
    {"Session failed", "La sesión falló"},
    {"CHECKING THE GAME FILES", "COMPROBANDO LOS ARCHIVOS DEL JUEGO"},
    {"Only the first time: Netplay makes sure every player has the same game.",
     "Solo la primera vez: Netplay comprueba que todos los jugadores tengan el mismo juego."},
    {"Esc or B: cancel", "Esc o B: cancelar"},

    // Netplay lobby, top to bottom
    {"HOST", "ANFITRIÓN"},
    {"CPU core for every player: %s", "Núcleo de CPU para todos: %s"},
    {"CPU core: the host's choice", "Núcleo de CPU: el que elija el anfitrión"},
    {"Input buffer: %u frames%s", "Búfer de entrada: %u frames%s"},
    {"INVITE YOUR FRIENDS", "INVITA A TUS AMIGOS"},
    {"Show", "Mostrar"},
    {"Hide", "Ocultar"},
    {"At home", "En casa"},
    {"Internet (Tailscale)", "Internet (Tailscale)"},
    {"Internet (public)", "Internet (pública)"},
    {"Copy", "Copiar"},
    {"Copied", "Copiado"},
    {"Your friends type this address in Join Netplay.",
     "Tus amigos escriben esta dirección en Unirse a Netplay."},
    {"Your friends type it in Join Netplay, under Invite code. Anyone who sees it can join: keep "
     "it off your stream.",
     "Tus amigos lo escriben en Unirse a Netplay, en Código de invitación. Quien lo vea puede "
     "entrar: no lo muestres en directo."},
    {"Checking your router...", "Consultando a tu router..."},
    {"Your router opened the port: friends can reach you.",
     "Tu router abrió el puerto: tus amigos pueden llegar a ti."},
    {"Shared connection (CGNAT): if friends can't get in, let another player host.",
     "Conexión compartida (CGNAT): si no logran entrar, que hospede otro jugador."},
    {"Your router kept the port closed: if friends can't get in, let another player host.",
     "Tu router no abrió el puerto: si no logran entrar, que hospede otro jugador."},
    {"Asking the invite server for a code...", "Pidiendo un código al servidor de invitaciones..."},
    {"The invite server did not answer. Check the internet connection, or close the room and "
     "host with Direct IP.",
     "El servidor de invitaciones no respondió. Revisa la conexión a internet, o cierra la sala "
     "y créala con IP directa."},
    {"No network found. Connect this computer to your Wi-Fi or to Tailscale.",
     "No se encontró ninguna red. Conecta este equipo a tu Wi-Fi o a Tailscale."},
    {"Waiting for the host to start the match.",
     "Esperando a que el anfitrión empiece la partida."},
    {"PLAYERS  \xC2\xB7  %d / 4", "JUGADORES  \xC2\xB7  %d / 4"},
    {"Online multiplayer \xC2\xB7 up to 4 players",
     "Multijugador en línea \xC2\xB7 hasta 4 jugadores"},
    {"Get ready", "Prepárate"},
    {"Avatar", "Avatar"},
    {"LET'S GO!", "¡VAMOS!"},
    {"NICE!", "¡BIEN!"},
    {"REMATCH?", "¿OTRA?"},
    {"LOL", "JAJAJA"},
    {"Free", "Libre"},
    {"(you)", "(tú)"},
    {"(host)", "(anfitrión)"},
    {"READY", "LISTO"},
    {"NOT READY", "NO LISTO"},
    {"OTHER GAME", "OTRO JUEGO"},
    {"THIS COMPUTER", "ESTE EQUIPO"},
    {"Local sideways Wii Remotes", "Wii Remotes horizontales en este equipo"},
    {"No controller connected: you play with the keyboard.",
     "No hay mandos conectados: juegas con el teclado."},
    {"No controller connected.", "No hay mandos conectados."},
    {"(the first one also answers to the keyboard)", "(el primero también responde al teclado)"},
    {"I'M READY", "ESTOY LISTO"},
    {"READY  \xC2\xB7  CANCEL", "LISTO  \xC2\xB7  CANCELAR"},
    {"START MATCH", "EMPEZAR PARTIDA"},
    {"Two seats taken and every racer ready are required",
     "Hacen falta dos puestos ocupados y que todos los que corren estén listos"},
    {"Press I'M READY when your controller is set.",
     "Pulsa ESTOY LISTO cuando tengas tu mando preparado."},
    // Netplay lobby: spectators and turns
    {"WATCHING", "MIRANDO"},
    {"WATCH", "MIRAR"},
    {"RACE", "CORRER"},
    {"SPECTATORS  \xC2\xB7  %d", "ESPECTADORES  \xC2\xB7  %d"},
    {"NEXT TURN", "SIGUIENTE TURNO"},
    {"Those who have waited longest take the seats; those who have raced longest go to watch "
     "to make room.",
     "Los que más llevan esperando ocupan los puestos; los que más llevan corriendo pasan a "
     "mirar para dejarles sitio."},
    {"Every seat is taken.", "Todos los puestos están ocupados."},
    {"Spectators chat among themselves", "Los espectadores chatean entre ellos"},
    {"Players in a seat don't see what spectators write.",
     "Los que están en un puesto no ven lo que escriben los espectadores."},
    {"Spectators' messages only reach spectators.",
     "Los mensajes de los espectadores solo los ven los espectadores."},
    {"You're watching. When you race, you play with the controllers ticked here.",
     "Estás mirando. Cuando te toque correr, juegas con los mandos marcados aquí."},
    {"Spectators don't need to be ready.", "Los espectadores no tienen que estar listos."},
    {"JOIN THE RACE", "ENTRAR A CORRER"},
    {"%s takes a seat", "%s ocupa un puesto"},
    {"%s goes to watch", "%s pasa a mirar"},
    {"LEAVE", "SALIR"},
    {"CLOSE ROOM", "CERRAR SALA"},
    {"Everyone leaves the room with you.", "Todos salen de la sala contigo."},
    // Netplay lobby events
    {"Game: %s", "Juego: %s"},
    {"%s joined", "%s se unió"},
    {"%s left", "%s salió"},
    {"Desync at frame %u", "Desincronización en el frame %u"},
    {"Desync at frame %u reported for %s", "Desincronización en el frame %u, detectada en %s"},
    {"Connection to the netplay host was lost", "Se perdió la conexión con el anfitrión"},
    {"Game start was aborted", "Se canceló el inicio de la partida"},
    // In-game menu (src/runtime/game_menu_draw.hpp)
    {"Paused", "Pausa"},
    {"The match keeps going while this menu is open.", "La partida sigue mientras este menú está abierto."},
    {"Continue", "Continuar"},
    {"Back to the launcher", "Volver al launcher"},
    {"Back to the lobby", "Volver al lobby"},
    {"Quit game", "Salir del juego"},
    {"Back to the launcher?", "¿Volver al launcher?"},
    {"Back to the lobby?", "¿Volver al lobby?"},
    {"Quit the game?", "¿Salir del juego?"},
    {"Progress the game hasn't saved will be lost.", "Se perderá el progreso que el juego no haya guardado."},
    {"The match ends for every player.", "La partida termina para todos los jugadores."},
    {"No", "No"},
    {"Yes", "Sí"},
    {"Accept", "Aceptar"},
    {"Go back", "Volver"},
    {"Quick settings", "Ajustes rápidos"},
    {"Changes apply at once and are kept for next time.", "Los cambios se aplican al momento y se guardan para la próxima vez."},
    {"Change", "Cambiar"},
    {"Higher looks sharper and needs a faster graphics card.", "Más alta se ve más nítida y pide una tarjeta gráfica más rápida."},
    {"See controls", "Ver controles"},
    {"Take screenshot", "Capturar pantalla"},
    {"Taking screenshot...", "Haciendo la captura..."},
    {"Screenshot saved \xC2\xB7 %d x %d", "Captura guardada \xC2\xB7 %d x %d"},
    {"Couldn't take the screenshot", "No se pudo hacer la captura"},
    // Keys on the in-game menu's Controls page (src/runtime/game_menu_controls.hpp)
    {"Enter", "Intro"},
    {"Left Shift", "Mayús izquierda"},
    {"Right Shift", "Mayús derecha"},
    {"Space", "Espacio"},
    {"Left Ctrl", "Ctrl izquierdo"},
    {"Backspace", "Retroceso"},
    {"Up arrow", "Flecha arriba"},
    {"Down arrow", "Flecha abajo"},
    {"Left arrow", "Flecha izquierda"},
    {"Right arrow", "Flecha derecha"},
    // Screenshots page (tools/launcher_gallery.hpp)
    {"Screenshots", "Capturas"},
    {"Taken with F9 or the in-game menu. Choose one to see it large.", "Hechas con F9 o desde el menú del juego. Elige una para verla en grande."},
    {"Open folder", "Abrir carpeta"},
    {"Screenshots: %d", "Capturas: %d"},
    {"No screenshots yet. Press F9 while playing, or Take screenshot in the in-game menu.", "Todavía no hay capturas. Pulsa F9 mientras juegas, o Capturar pantalla en el menú del juego."},
    {"All screenshots", "Todas las capturas"},
    {"Delete", "Borrar"},
    {"Loading...", "Cargando..."},
    {"This picture can't be read.", "Esta imagen no se puede leer."},
    {"< Newer", "< Más reciente"},
    {"Older >", "Más antigua >"},
    {"Delete this screenshot?", "¿Borrar esta captura?"},
    {"It is removed from your computer for good.", "Se borra de tu equipo para siempre."},
    {"Couldn't delete it: %s", "No se pudo borrar: %s"},
    // Complete save (Game Files, tools/launcher_save.hpp)
    {"COMPLETE SAVE", "PARTIDA COMPLETA"},
    {"The whole game completed, with everything unlocked. Your own save is kept, and Restore my save brings it back.", "El juego completado entero, con todo desbloqueado. Tu partida se guarda aparte y «Recuperar mi partida» la devuelve."},
    {"Play once, until the game makes its save, then come back.", "Juega una vez, hasta que el juego cree su partida, y vuelve aquí."},
    {"Install complete save", "Instalar partida completa"},
    {"Restore my save", "Recuperar mi partida"},
    {"Install the complete save?", "¿Instalar la partida completa?"},
    {"Your progress is replaced by the complete save. A copy of your save is kept first, and Restore my save brings it back.", "Tu progreso se sustituye por la partida completa. Antes se guarda una copia de tu partida, y «Recuperar mi partida» la devuelve."},
    {"Install", "Instalar"},
    {"Bring your save back?", "¿Recuperar tu partida?"},
    {"Your save from before the complete save comes back, in place of the current one.", "Vuelve tu partida de antes de la partida completa, en lugar de la actual."},
    {"Restore", "Recuperar"},
    {"Complete save installed. Your own save is kept in %s.", "Partida completa instalada. Tu partida está guardada en %s."},
    {"Your save couldn't be copied, so nothing changed: %s", "No se pudo copiar tu partida, así que no se cambió nada: %s"},
    {"Couldn't write the save: %s", "No se pudo escribir la partida: %s"},
    {"Your save is back.", "Tu partida ha vuelto."},
    // Audio (Settings)
    {"AUDIO", "AUDIO"},
    {"Also in the in-game menu's Quick settings.", "También en los Ajustes rápidos del menú del juego."},
    {"Launcher and lobby music", "Música del launcher y del lobby"},
    {"The launcher's music and sounds, the Netplay lobby's music and the in-game menu's sounds.",
     "La música y los sonidos del launcher, la música del lobby de Netplay y los sonidos del menú "
     "del juego."},
    // Window size (Settings)
    {"Window size", "Tamaño de la ventana"},
    {"Automatic", "Automático"},
    {"Fits your screen.", "Se ajusta a tu pantalla."},
    {"The game window's size when it isn't fullscreen. How sharp the game looks is the internal resolution, in Graphics.", "El tamaño de la ventana del juego cuando no está en pantalla completa. Lo nítido que se ve el juego lo decide la resolución interna, en Gráficos."},
    // Screenshots (Settings)
    {"Screenshot resolution", "Resolución de las capturas"},
    {"Same as the game", "Igual que el juego"},
    {"F9 or Take screenshot in the in-game menu. The game is drawn at this resolution just for the picture, never below its own.", "F9 o Capturar pantalla en el menú del juego. El juego se dibuja a esta resolución solo para la foto, nunca por debajo de la suya."},
    // Picture effects and the game's volume (Settings and Quick settings)
    {"Visual effect", "Efecto visual"},
    {"Game volume", "Volumen del juego"},
    {"Drawn over the game's picture. Light enough for integrated graphics.", "Se dibuja sobre la imagen del juego. Es ligero, apto para gráficos integrados."},
    {"SR-Source starts with its lightest settings, so it runs well on any PC. A higher internal resolution or a visual effect looks better and asks more of the graphics card: raise them while the game keeps 60 FPS (the FPS counter, in Display, shows them).",
     "SR-Source empieza con sus ajustes más ligeros, para que vaya bien en cualquier PC. Una resolución interna más alta o un efecto visual se ven mejor y le piden más a la tarjeta gráfica: súbelos mientras el juego se mantenga a 60 FPS (el contador de FPS, en Pantalla, los muestra)."},
    {"The game's picture as it is.", "La imagen del juego tal cual."},
    {"Remaster", "Remasterizado"},
    {"Crisper detail, richer colors, glowing lights and soft shadows in the corners, like a remaster.",
     "Más nitidez, colores más ricos, luces que brillan y sombras suaves en los rincones, como en una remasterización."},
    {"Anime outline", "Contorno anime"},
    {"Clean ink lines and flat, bright colors, like an anime. The lines go round everything on screen, not only the characters.",
     "Líneas de tinta limpias y colores planos y vivos, como en un anime. Las líneas rodean todo lo que hay en pantalla, no solo a los personajes."},
    {"CRT", "CRT"},
    {"Scanlines and darker corners, like an old TV.", "Líneas de escaneo y esquinas más oscuras, como un televisor antiguo."},
    // Mods & expansions page
    {"Mods & expansions", "Mods y expansiones"},
    {"Open Mods & expansions", "Abrir Mods y expansiones"},
    {"Mods change the game or add to it when it starts, without touching your copy of it.", "Los mods cambian el juego o le añaden cosas al iniciarlo, sin tocar tu copia."},
    {"INSTALLED MODS", "MODS INSTALADOS"},
    {"No mods installed yet.", "Todavía no hay mods instalados."},
    {"1 on", "1 activado"},
    {"%d on", "%d activados"},
    {"Code mods (.mgm), always loaded", "Mods de código (.mgm), siempre cargados"},
    {"%s can't be used: %s", "%s no se puede usar: %s"},
    {"Each mod is a folder in this one, with a mod.ini and a files folder, a textures folder, a "
     "patches.ini or several of them; the README says how to make one. In Netplay, every player "
     "needs the same mods on, except texture packs.",
     "Cada mod es una carpeta dentro de esta, con un mod.ini y una carpeta files, una carpeta "
     "textures, un patches.ini o varios de ellos; el README explica cómo hacer uno. En Netplay, "
     "todos los jugadores necesitan los mismos mods activados, salvo los paquetes de texturas."},
    {"Refresh", "Actualizar"},
    {"it has no mod.ini", "no tiene mod.ini"},
    {"its mod.ini doesn't say which game it is for (game=RS9E8P, for example)",
     "su mod.ini no dice para qué juego es (por ejemplo, game=RS9E8P)"},
    {"it has no files folder, textures folder or patches.ini",
     "no tiene carpeta files, carpeta textures ni patches.ini"},
    {"Textures", "Texturas"},
    {"Data patches", "Parches"},
    {"EXPANSIONS", "EXPANSIONES"},
    {"PLANNED", "PLANEADO"},
    {"Story campaigns, characters, tracks and more, made by the community, without changing the original game files.", "Campañas de historia, personajes, pistas y más, creados por la comunidad, sin modificar los archivos originales del juego."},
    {"A long-term goal of the project.", "Una meta a largo plazo del proyecto."},
    {"IN THIS VERSION", "EN ESTA VERSIÓN"},
    {"License: %s", "Licencia: %s"},
    // Moving through the launcher with a gamepad
    {"Newer / older", "Más reciente / más antigua"},
};
// clang-format on

// The same texts in Japanese, in the same order and groups.
// clang-format off
inline constexpr Translation JAPANESE_TEXTS[] = {
    // Top bar, sidebar and footer
    {"PLAY", "プレイ"},
    {"Picture & sound", "映像とサウンド"},
    {"What's new", "パッチノート"},
    {"What's new?", "パッチノート"},
    {"Netplay", "ネットプレイ"},
    {"Close", "閉じる"},
    {"Settings", "設定"},
    {"Controls", "操作"},
    {"Game Files", "ゲームファイル"},
    {"Credits", "クレジット"},
    {"LANGUAGE", "言語"},
    {"Off", "オフ"},
    {"System (%s)", "システム（%s）"},
    {"Controller: %s", "コントローラー：%s"},
    // PLAY page
    {"GAME READY \xC2\xB7 %s", "プレイ準備完了 · %s"},
    {"Start from savestate", "ステートセーブから始める"},
    {"Normal boot", "通常起動"},
    {"Latest - %s", "最新 - %s"},
    {"Savestates are available for solo play only.", "ステートセーブは一人プレイでのみ使えます。"},
    {"Host Netplay", "ネットプレイを作成"},
    {"Join Netplay", "ネットプレイに参加"},
    {"Host a session", "セッションを作成"},
    {"Join a session", "セッションに参加"},
    {"INVITE CODE", "招待コード"},
    {"DIRECT IP", "IP直接接続"},
    {"When the room opens you get a code. Your friends type it in Join Netplay, and nobody sees "
     "your IP.",
     "ルームを開くとコードが発行されます。友達が「ネットプレイに参加」でそれを入力すれ"
     "ば、あなたのIPは誰にも見えません。"},
    {"Type the code the host gave you.", "ホストから受け取ったコードを入力してください。"},
    {"Other players connect to this computer's address and UDP port. For the same network or "
     "Tailscale.",
     "ほかのプレイヤーはこのPCのアドレスとUDPポートに接続します。同じネットワーク"
     "内かTailscale向けです。"},
    {"Enter the address and UDP port of the player who hosts. For the same network or Tailscale.",
     "ホストするプレイヤーのアドレスとUDPポートを入力してください。同じネットワーク"
     "内かTailscale向けです。"},
    {"Careful: an IP address identifies your connection. Don't show it on stream or share it in "
     "public.",
     "注意：IPアドレスからあなたの接続が特定できます。配信に映したり、公開の場で共有"
     "したりしないでください。"},
    {"Invite code", "招待コード"},
    {"Invite codes", "招待コード"},
    {"Dolphin's public server (stun.dolphin-emu.org)", "Dolphinの公開サーバー（stun.dolphin-emu.org）"},
    {"An invite code has 8 characters (numbers and letters a-f).", "招待コードは8文字です（数字とa〜fの英字）。"},
    {"Every player needs the same Sonic Riders: Source release and game files. Everyone plays "
     "with the host's CPU core.",
     "全員が同じSonic\u00A0Riders:\u00A0Sourceのバージョンとゲームファイルを使う必要があります。CPUコ"
     "アは全員ホストのものを使います。"},
    {"Nickname", "ニックネーム"},
    {"Host / IP", "ホスト / IP"},
    {"UDP port", "UDPポート"},
    {"Automatic input buffer", "入力バッファを自動調整"},
    {"Buffer frames", "バッファ（フレーム）"},
    {"Host", "作成"},
    {"Join", "参加"},
    {"Cancel", "キャンセル"},
    {"GAME NOT INSTALLED", "ゲーム未インストール"},
    {"No extracted game is configured yet.", "展開済みのゲームがまだ設定されていません。"},
    {"Open Game Files to select and extract your game.", "「ゲームファイル」でゲームを選んで展開してください。"},
    {"Go to Game Files", "ゲームファイルへ"},
    // PLAY page summary cards
    {"TIME PLAYED", "プレイ時間"},
    {"CONTROLS", "操作"},
    {"DISPLAY", "画面"},
    {"MODS", "MOD"},
    {"Not played yet", "未プレイ"},
    {"Under a minute", "1分未満"},
    {"Keyboard only", "キーボードのみ"},
    {"Keyboard", "キーボード"},
    {"Not detected", "未検出"},
    {"Your controller isn't connected; the keyboard still works.\nOpen Controls",
     "コントローラーが接続されていません。キーボードは使えます。\n「操作」を開く"},
    {"Open Controls", "「操作」を開く"},
    {"Open Settings", "「設定」を開く"},
    {"PATCH NOTES", "パッチノート"},
    {"%s \xC2\xB7 Fullscreen", "%s · フルスクリーン"},
    {"%s \xC2\xB7 Window", "%s · ウィンドウ"},
    {"%s \xC2\xB7 Full", "%s · 全画面"},
    {"%s \xC2\xB7 Win", "%s · ウィンドウ"},
    {"None", "なし"},
    {"Mods go in %s", "MODは %s に入れてください"},
    // Settings page
    {"CPU CORE", "CPUコア"},
    {"JIT64 (recommended)", "JIT64（推奨）"},
    {"StaticRecomp (experimental)", "StaticRecomp（実験的）"},
    {"JIT64 is the validated full-speed mode. StaticRecomp runs the recompiled game code and is "
     "still being optimized.",
     "JIT64は動作確認済みのフルスピードモードです。StaticRecompは再コ"
     "ンパイルしたゲームコードを実行するモードで、現在も最適化中です。"},
    {"Netplay: everyone plays with the host's CPU core.", "ネットプレイ：全員がホストのCPUコアでプレイします。"},
    {"MODERNGEKKO_STATICRECOMP=%s is set in the environment and overrides this setting.",
     "環境変数 MODERNGEKKO_STATICRECOMP=%s が設定されてい"
     "るため、この設定より優先されます。"},
    {"GRAPHICS", "グラフィック"},
    {"Graphics backend", "グラフィックバックエンド"},
    {"Internal resolution", "内部解像度"},
    {"Aspect ratio", "アスペクト比"},
    {"16:9 (Widescreen)", "16:9（ワイド）"},
    {"Custom (experimental)", "カスタム（試験的）"},
    {"The shape you choose, such as 16:10, 21:9 or 32:9. The race keeps its proportions; menus "
     "and the HUD may look stretched.",
     "16:10、21:9、32:9など、選んだ比率で表示します。レースの比率は保たれますが、メニューやHUD"
     "は引き伸ばされて見えることがあります。"},
    {"Shape", "比率"},
    {"In a window of another shape, bars fill the rest. In fullscreen, choose your screen's "
     "shape.",
     "比率の違うウィンドウでは、余白に帯が入ります。フルスクリーンでは、お使いの画面の比率を"
     "選んでください。"},
    {"Use whole numbers up to 100, from 1:1 to 6:1 (as wide as it is tall, up to six times "
     "wider). The game keeps the last shape that was right.",
     "100までの整数で、1:1から6:1まで（縦と同じ幅から6倍の幅まで）指定してください。ゲームは"
     "最後に正しかった比率を使います。"},
    {"The game draws in widescreen, stretched to fill the window whatever its shape. A game made "
     "for 4:3 is stretched too. Best for most screens.",
     "ゲームをワイド画面で描画し、ウィンドウの形に関係なく全体に引き伸ばして表示します。4:3向け"
     "のゲームも引き伸ばされます。ほとんどの画面に最適です。"},
    {"The game's 4:3 picture, stretched to fill the window.",
     "ゲームの4:3の映像を、ウィンドウ全体に引き伸ばして表示します。"},
    {"Netplay: the host's 16:9 or 4:3 choice applies to every player.",
     "ネットプレイ：ホストが選んだ16:9か4:3が全員に適用されます。"},
    {"4:3 borders", "4:3の壁紙"},
    {"Random", "ランダム"},
    {"The 4:3 picture fills the window, as it is.",
     "4:3の映像をそのままウィンドウ全体に表示します。"},
    {"One picked at random each time the game opens.",
     "ゲームを起動するたびにランダムに選ばれます。"},
    {"With a border, the 4:3 picture keeps its shape and the moving border fills the sides. In "
     "Netplay too, only you see your choice.",
     "壁紙を選ぶと、4:3の映像はそのままの形で、左右を動く壁紙が埋めます。ネットプレイでも、選んだ"
     "壁紙は自分の画面だけに表示されます。"},
    {"Start in fullscreen", "フルスクリーンで起動"},
    {"The game fills the screen, and so do its loading screen and the Netplay lobby.",
     "ゲームを全画面で表示します。読み込み画面とネットプレイのロビーも全画面になります。"},
    {"VSync", "VSync"},
    {"The picture waits for your screen's refresh, so no line cuts across it (tearing). The "
     "controls answer a little later. The game runs at its 60 FPS either way.",
     "画面のリフレッシュに合わせて表示し、映像の横ずれをなくします。操作への反応はほんのわずか長くなります。どちらでもゲームは60 FPSで動きます。"},
    {"FPS counter", "FPSカウンター"},
    {"Hidden", "表示しない"},
    {"Top left", "左上"},
    {"Top right", "右上"},
    {"Bottom left", "左下"},
    {"Bottom right", "右下"},
    {"Frames per second and milliseconds per frame, small in a corner. It costs the game next to nothing.",
     "1秒あたりのフレーム数と1フレームの時間（ms）を、画面のすみに表示します。とても軽く、ゲームの動きは変わりません。"},
    // Credits page
    {"Sonic Riders: Source is an independent fan project. It is not affiliated with or endorsed "
     "by SEGA.",
     "Sonic\u00A0Riders:\u00A0Sourceは非公式のファンプロジェクトです。セガとは関係がなく、セガの承認も受"
     "けていません。"},
    {"CREATED BY", "制作"},
    {"With the contributors and testers of Sonic Riders: Source, for research, development and "
     "testing.",
     "Sonic\u00A0Riders:\u00A0Sourceの協力者とテスターの皆さんとともに：調査、開発、テスト。"},
    {"BUILT ON", "使用技術"},
    {"Static recompilation framework", "静的再コンパイルのフレームワーク"},
    {"Runtime for GameCube/Wii recomps, by Hyperway", "GameCube/Wii再コンパイル用ランタイム（Hyperway制作）"},
    {"Recomp template", "再コンパイル用テンプレート"},
    {"Literally God / MrPoloGit, who also added macOS support",
     "Literally God / MrPoloGit（macOS対応も追加）"},
    {"The Dolphin Team and its contributors", "Dolphinチームと協力者の皆さん"},
    {"LICENSES", "ライセンス"},
    {"GNU GPL v2 or later", "GNU GPL v2以降"},
    {"zlib License", "zlibライセンス"},
    {"MIT License", "MITライセンス"},
    {"Sonic Riders: Zero Gravity and its characters are trademarks of SEGA. Play with your own "
     "legally obtained copy of the game.",
     "Sonic Riders: Zero Gravity（ソニックライダーズ シュー"
     "ティングスターストーリー）とそのキャラクターはセガの商標です。正規に入手したご自"
     "身のゲームでプレイしてください。"},
    {"Sonic Riders, Sonic Riders: Zero Gravity and their characters are trademarks of SEGA. Play "
     "with your own legally obtained copies of the games.",
     "Sonic Riders（ソニックライダーズ）、Sonic Riders: Zero Gravity（ソニックライダーズ シュー"
     "ティングスターストーリー）とそのキャラクターはセガの商標です。正規に入手したご自"
     "身のゲームでプレイしてください。"},
    {"Opened in your browser and copied to the clipboard", "ブラウザで開き、クリップボードにコピーしました"},
    // Check for updates: the Credits page's VERSION panel and the top bar
    {"VERSION", "バージョン"},
    {"Version %s", "バージョン %s"},
    {"Check for updates", "アップデートを確認"},
    {"Looking on GitHub...", "GitHubを確認中..."},
    {"You have the latest version.", "最新バージョンです。"},
    {"A new version is available: %s", "新しいバージョンがあります：%s"},
    {"Open the download page", "ダウンロードページを開く"},
    {"No version has been published on GitHub yet.", "GitHubにはまだバージョンが公開されていません。"},
    {"Couldn't check. Check your internet connection.", "確認できませんでした。インターネット接続を確認してください。"},
    {"Check for updates when the launcher opens", "ランチャー起動時にアップデートを確認"},
    {"NEW VERSION \xC2\xB7 %s", "新バージョン · %s"},
    // Controls page
    {"CONNECTED", "接続中"},
    {"KEYBOARD ONLY", "キーボードのみ"},
    {"NOT DETECTED", "未検出"},
    {"No SDL gamepad detected", "SDLゲームパッドが見つかりません"},
    {"%s is created the first time you play.", "%s は初回プレイ時に作成されます。"},
    {"1 GameCube controller mapped", "ゲームキューブコントローラー1台を設定済み"},
    {"1 sideways Wii Remote mapped", "横持ちWiiリモコン1台を設定済み"},
    {"%s now uses %s with the same buttons", "%s は同じボタン配置のまま %s を使います"},
    {"Keyboard only. A controller you connect is added to the same profile.",
     "キーボードのみ。コントローラーを接続すると同じプロファイルに追加されます。"},
    {"Using existing %s", "既存の %s を使用中"},
    {"%s has no configured controller device", "%s にはコントローラーが設定されていません"},
    {"Connect an SDL-compatible controller before playing", "プレイする前にSDL対応コントローラーを接続してください"},
    // Controls page: the buttons and their drawings
    {"Controller", "コントローラー"},
    {"edited by hand", "手動で編集"},
    {"not set", "未設定"},
    {"KEYBOARD", "キーボード"},
    {"BUTTONS", "ボタン"},
    {"KEYS", "キー"},
    {"CHANGE", "変更"},
    {"CANCEL", "キャンセル"},
    {"RESET TO DEFAULT", "初期設定に戻す"},
    {"PRESS AGAIN TO RESET", "もう一度押すと初期設定に戻ります"},
    {"Press the new button... (%d)", "新しいボタンを押してください（%d）"},
    {"Press the new key...", "新しいキーを押してください"},
    {"%s can't be used. Press another key.", "%sは使えません。ほかのキーを押してください。"},
    {"Choose a row to change its button. Pressed buttons light up.",
     "行を選ぶとボタンを変更できます。押したボタンが光ります。"},
    {"Choose a row to change its key. Pressed keys light up.",
     "行を選ぶとキーを変更できます。押したキーが光ります。"},
    {"MOVEMENT", "移動"},
    {"C-STICK", "Cスティック"},
    {"D-PAD", "十字キー"},
    {"C-stick up", "Cスティック上"},
    {"C-stick down", "Cスティック下"},
    {"C-stick left", "Cスティック左"},
    {"C-stick right", "Cスティック右"},
    {"Stick up", "スティック上"},
    {"Stick down", "スティック下"},
    {"Stick left", "スティック左"},
    {"Stick right", "スティック右"},
    {"Connect the controller to change its buttons.",
     "ボタンを変えるには、コントローラーをつないでください。"},
    {"%s now answers to %s", "%sを%sにしました"},
    {"%s and %s swapped", "%sと%sを入れ替えました"},
    {"Buttons back to default", "初期設定に戻しました"},
    {"Stick", "スティック"},
    {"Menu", "メニュー"},
    {"D-Pad", "十字キー"},
    {"Shake", "振る"},
    {"L trigger", "Lトリガー"},
    {"R trigger", "Rトリガー"},
    {"Left stick left", "左スティック左"},
    {"Left stick right", "左スティック右"},
    {"Left stick up", "左スティック上"},
    {"Left stick down", "左スティック下"},
    {"Right stick left", "右スティック左"},
    {"Right stick right", "右スティック右"},
    {"Right stick up", "右スティック上"},
    {"Right stick down", "右スティック下"},
    {"Cross", "×ボタン"},
    {"Circle", "○ボタン"},
    {"Square", "□ボタン"},
    {"Triangle", "△ボタン"},
    {"South button", "下ボタン"},
    {"East button", "右ボタン"},
    {"West button", "左ボタン"},
    {"North button", "上ボタン"},
    {"Back", "バック"},
    {"L stick press", "Lスティック押し込み"},
    {"R stick press", "Rスティック押し込み"},
    {"L shoulder", "Lショルダー"},
    {"R shoulder", "Rショルダー"},
    {"D-pad up", "十字キー上"},
    {"D-pad down", "十字キー下"},
    {"D-pad left", "十字キー左"},
    {"D-pad right", "十字キー右"},
    {"Arrow keys", "矢印キー"},
    {"D-pad", "十字キー"},
    {"Left stick", "左スティック"},
    {"Right stick", "右スティック"},
    // Game Files page and disc extraction
    {"Use your own copy of the game as an ISO, WBFS or RVZ image. It is extracted once and "
     "reused afterwards.",
     "ご自身のゲームをISO、WBFS、RVZイメージで用意してください。展開は一度だ"
     "けで、以降はそのまま使われます。"},
    {"INSTALLED GAME", "インストール済みのゲーム"},
    {"NOT INSTALLED", "未インストール"},
    {"Select a disc image below and extract it.", "下でディスクイメージを選んで展開してください。"},
    // A build with more than one game
    {"INSTALLED GAMES", "インストール済みのゲーム"},
    {"NOT INSTALLED \xC2\xB7 %s", "未インストール · %s"},
    {"Select its disc image below and extract it.", "下でこのゲームのディスクイメージを選んで展開してください。"},
    {"Choose your game", "ゲームを選択"},
    {"Not installed: extract it in Game Files.", "未インストール：「ゲームファイル」で展開してください。"},
    {"Game", "ゲーム"},
    {"Everyone chooses the same game as the host.", "全員がホストと同じゲームを選んでください。"},
    // The game selection screen
    {"SELECT YOUR GAME", "ゲームセレクト"},
    {"LAUNCH", "起動"},
    {"Switch", "切り替え"},
    {"Choose", "決定"},
    {"DISC IMAGE", "ディスクイメージ"},
    {"No ISO, WBFS, or RVZ selected", "ISO、WBFS、RVZが選択されていません"},
    {"Browse for ISO / WBFS / RVZ", "ISO / WBFS / RVZを選ぶ"},
    {"Disc images", "ディスクイメージ"},
    {"Extract Game", "ゲームを展開"},
    {"Opening %s", "%s を開いています"},
    {"Preparing the disc", "ディスクを準備中"},
    {"can't start the disc preparer: %s", "ディスク準備ツールを起動できません：%s"},
    {"Preparing the disc failed", "ディスクの準備に失敗しました"},
    {"this disc is not the pinned patched release", "このディスクは指定のパッチ済みバージョンではありません"},
    {"Image rejected: the selected file is not a valid disc image.",
     "イメージを読み込めません：選択したファイルは有効なディスクイメージではありません。"},
    {"Image rejected: the prepared disc image could not be opened.",
     "イメージを読み込めません：準備したディスクイメージを開けませんでした。"},
    {"The game's files could not be read from the disc image.",
     "ディスクイメージからゲームのファイルを読み込めませんでした。"},
    {"the selected image has an invalid disc ID", "選択したイメージのディスクIDが正しくありません"},
    {"this frontend requires disc ID %s; selected %s", "このランチャーにはディスクID %s が必要です（選択したもの：%s）"},
    {"existing extraction patching failed: %s", "既存の展開データへのパッチに失敗しました：%s"},
    {"Using existing extraction", "既存の展開データを使用中"},
    {"can't create extraction directory: %s", "展開先フォルダーを作成できません：%s"},
    {"Extracting system data", "システムデータを展開中"},
    {"The disc's system data could not be extracted.", "ディスクのシステムデータを展開できませんでした。"},
    {"Extracting game files", "ゲームファイルを展開中"},
    {"Extracting %s", "%s を展開中"},
    {"extracted DOL patching failed: %s", "展開したDOLへのパッチに失敗しました：%s"},
    {"extracted game validation failed: %s", "展開したゲームの確認に失敗しました：%s"},
    {"can't publish extracted game: %s", "展開したゲームを保存できません：%s"},
    {"Extraction complete", "展開が完了しました"},
    {"expected disc ID %s, found %s", "ディスクID %s が必要ですが、%s でした"},
    {"main DOL does not match the pinned release", "メインDOLが指定のバージョンと一致しません"},
    {"_Main.rel does not match the pinned release", "_Main.relが指定のバージョンと一致しません"},
    {"game assets do not match the pinned release", "ゲームデータが指定のバージョンと一致しません"},
    // Starting the game
    {"Launch failed", "起動に失敗しました"},
    {"Could not start %s: %s", "%s を起動できませんでした：%s"},
    {"The game process could not be monitored: %s", "ゲームのプロセスを監視できませんでした：%s"},
    {"The host is running an incompatible netplay build. Both players must use the same "
     "release.",
     "ホストのネットプレイ版と互換性がありません。両方のプレイヤーが同じバージョンを使"
     "う必要があります。"},
    {"The extracted game, the mods turned on or the recomp module don't match the host's. Every "
     "player needs the same game revision, release and mods.",
     "展開したゲーム、有効なMOD、または再コンパイルモジュールがホストと一致しません。全員"
     "に同じゲームのリビジョン、バージョン、MODが必要です。"},
    {"All four controller slots are already occupied.", "4つのコントローラー枠はすべて埋まっています。"},
    {"The host has already started the game.", "ホストはすでにゲームを開始しています。"},
    {"The room is full: it holds 8 people.", "ルームは満員です（8人まで）。"},
    {"The nickname was rejected by the host.", "ホストにニックネームを拒否されました。"},
    {"No room has that invite code. Check that it is typed right and that the host's room is "
     "still open.",
     "その招待コードのルームはありません。入力が正しいか、ホストのルームがまだ開いてい"
     "るか確認してください。"},
    {"The room exists, but the host's computer did not answer. The host can close the room, "
     "open it again and share the new code.",
     "ルームはありますが、ホストのPCが応答しませんでした。ホストはルームを閉じて開き"
     "直し、新しいコードを共有してください。"},
    {"The room exists, but your two connections could not reach each other. Some internet "
     "providers and mobile data don't allow it. Try with the other player hosting. In the "
     "same house, use Direct IP with the At home address.",
     "ルームはありますが、2人のPCがお互いに接続できませんでした。インターネットのプ"
     "ロバイダーやモバイルデータによっては、これができません。もう1人のプレイヤーがホ"
     "ストになって試してください。同じ家の中では、「自宅」のアドレスでIP直接接続を使っ"
     "てください。"},
    {"The invite server did not answer. Check your internet connection and try again.",
     "招待サーバーから応答がありません。インターネット接続を確認して、もう一度お試しく"
     "ださい。"},
    {"Could not reach the host. Check the address and the UDP port. If they are right, the "
     "host's firewall or router is blocking the game (on Windows, the host can allow it in "
     "Host Netplay), or try an invite code.",
     "ホストに接続できませんでした。アドレスとUDPポートを確認してください。正しい場"
     "合は、ホストのファイアウォールかルーターがゲームをブロックしています"
     "（Windowsでは、ホストが「ネットプレイを作成」で許可できます）。招待コードも"
     "お試しください。"},
    {"If your friends can't connect, the Windows firewall may be blocking the game. Windows asks "
     "for permission to change it.",
     "友達が接続できない場合は、Windowsのファイアウォールがゲームをブロックしている可能性"
     "があります。変更にはWindowsが許可を求めます。"},
    {"Allow the game in the Windows firewall", "Windowsのファイアウォールでゲームを許可"},
    {"Waiting for Windows...", "Windowsを待っています..."},
    {"Done: Windows lets Netplay connections in.",
     "完了：Windowsはネットプレイの接続を受け入れます。"},
    {"Windows did not get permission: nothing changed.",
     "Windowsは許可を得られませんでした。何も変更されていません。"},
    {"Windows could not change its firewall. The README says how to allow the game by hand.",
     "Windowsはファイアウォールを変更できませんでした。手動で許可する方法はREADMEにあります。"},
    {"If your friends can't connect, your firewall may be blocking UDP port %d: the README says "
     "how to open it.",
     "友達が接続できない場合は、ファイアウォールがUDPポート%dをブロックしている可能性があり"
     "ます。開く方法はREADMEにあります。"},
    {"Could not create the netplay session. Check the UDP port and firewall settings.",
     "ネットプレイのセッションを作成できませんでした。UDPポートとファイアウォールの"
     "設定を確認してください。"},
    {"The game process exited with code %d.", "ゲームのプロセスがコード %d で終了しました。"},
    {"The graphics backend (%s) could not start: your graphics card or its driver may not "
     "support it. Choose another one in Settings, under GRAPHICS, and press PLAY again.",
     "グラフィックバックエンド（%s）を開始できませんでした。お使いのグラフィックカードまたはドライバーが"
     "対応していない可能性があります。設定の「グラフィック」で別のものを選び、もう一度「プレイ」を押して"
     "ください。"},
    {"On Windows, Direct3D 11 works on almost every PC.",
     "Windowsでは、Direct3D 11はほとんどのPCで動作します。"},
    {"Could not join", "参加できませんでした"},
    {"Open the log folder", "ログのフォルダーを開く"},
    {"OK", "OK"},
    {"Developed by %s", "開発：%s"},
    {"PRESS ANY BUTTON", "ボタンを押してください"},
    {"PREPARING RESOURCES", "リソースを準備中"},
    {"NOW PLAYING", "ミュージック"},
    {"CHAT", "チャット"},
    {"No messages yet.", "チャットはまだありません"},
    {"SEND", "発言"},
    {"Write a message", "メッセージを入力"},
    {"You", "あなた"},
    {"SPECIAL THANKS", "スペシャルサンクス"},
    {"Session failed", "セッションに失敗しました"},
    {"CHECKING THE GAME FILES", "ゲームファイルを確認中"},
    {"Only the first time: Netplay makes sure every player has the same game.",
     "初回のみ：ネットプレイでは全員が同じゲームを持っているか確認します。"},
    {"Esc or B: cancel", "Esc か B：キャンセル"},
    // Netplay lobby, top to bottom
    {"HOST", "ホスト"},
    {"CPU core for every player: %s", "全員のCPUコア：%s"},
    {"CPU core: the host's choice", "CPUコア：ホストの設定"},
    {"Input buffer: %u frames%s", "入力バッファ：%u フレーム%s"},
    {"INVITE YOUR FRIENDS", "友達を招待"},
    {"Show", "表示"},
    {"Hide", "隠す"},
    {"At home", "自宅"},
    {"Internet (Tailscale)", "インターネット（Tailscale）"},
    {"Internet (public)", "インターネット（公開）"},
    {"Copy", "コピー"},
    {"Copied", "コピーしました"},
    {"Your friends type this address in Join Netplay.", "友達は「ネットプレイに参加」でこのアドレスを入力します。"},
    {"Your friends type it in Join Netplay, under Invite code. Anyone who sees it can join: keep "
     "it off your stream.",
     "友達は「ネットプレイに参加」の招待コード欄にこれを入力します。見た人は誰でも参加"
     "できるので、配信には映さないでください。"},
    {"Checking your router...", "ルーターを確認しています..."},
    {"Your router opened the port: friends can reach you.", "ルーターがポートを開きました。友達も接続できます。"},
    {"Shared connection (CGNAT): if friends can't get in, let another player host.",
     "接続が共有されています（CGNAT）。入れない場合は、ほかの人がホストになってく"
     "ださい。"},
    {"Your router kept the port closed: if friends can't get in, let another player host.",
     "ルーターがポートを開きませんでした。入れない場合は、ほかの人がホストになってくだ"
     "さい。"},
    {"Asking the invite server for a code...", "招待サーバーにコードを問い合わせ中..."},
    {"The invite server did not answer. Check the internet connection, or close the room and "
     "host with Direct IP.",
     "招待サーバーから応答がありません。インターネット接続を確認するか、ルームを閉じて"
     "IP直接接続で作成してください。"},
    {"No network found. Connect this computer to your Wi-Fi or to Tailscale.",
     "ネットワークが見つかりません。このPCをWi-FiかTailscaleに接続して"
     "ください。"},
    {"Waiting for the host to start the match.", "ホストが試合を始めるのを待っています。"},
    {"PLAYERS  \xC2\xB7  %d / 4", "プレイヤー  ·  %d / 4"},
    {"Online multiplayer \xC2\xB7 up to 4 players", "オンラインマルチプレイ・最大4人"},
    {"Get ready", "まもなくスタート"},
    {"Avatar", "アバター"},
    {"LET'S GO!", "いくぞ!"},
    {"NICE!", "ナイス!"},
    {"REMATCH?", "もう一回?"},
    {"LOL", "www"},
    {"Free", "空き"},
    {"(you)", "（あなた）"},
    {"(host)", "（ホスト）"},
    {"READY", "準備完了"},
    {"NOT READY", "準備中"},
    {"OTHER GAME", "別のゲーム"},
    {"THIS COMPUTER", "このPC"},
    {"Local sideways Wii Remotes", "このPCの横持ちWiiリモコン"},
    {"No controller connected: you play with the keyboard.", "コントローラーが接続されていません：キーボードでプレイします。"},
    {"No controller connected.", "コントローラーが接続されていません。"},
    {"(the first one also answers to the keyboard)", "（1台目はキーボードでも操作できます）"},
    {"I'M READY", "準備OK"},
    {"READY  \xC2\xB7  CANCEL", "準備OK  ·  取り消す"},
    {"START MATCH", "試合開始"},
    {"Two seats taken and every racer ready are required", "枠2つと、走る人全員の準備完了が必要です"},
    {"Press I'M READY when your controller is set.", "コントローラーの準備ができたら「準備OK」を押してください。"},
    // Netplay lobby: spectators and turns
    {"WATCHING", "見ている"},
    {"WATCH", "見る"},
    {"RACE", "走る"},
    {"SPECTATORS  \xC2\xB7  %d", "見る人  ·  %d"},
    {"NEXT TURN", "交代"},
    {"Those who have waited longest take the seats; those who have raced longest go to watch "
     "to make room.",
     "いちばん長く待っている人が枠に入り、いちばん長く走った人から見る方に回ります。"},
    {"Every seat is taken.", "枠はすべて埋まっています。"},
    {"Spectators chat among themselves", "見る人のチャットは見る人だけ"},
    {"Players in a seat don't see what spectators write.",
     "枠に入っているプレイヤーには、見る人のメッセージが見えません。"},
    {"Spectators' messages only reach spectators.", "見る人のメッセージは見る人にだけ見えます。"},
    {"You're watching. When you race, you play with the controllers ticked here.",
     "見ています。走るときは、ここで選んだコントローラーを使います。"},
    {"Spectators don't need to be ready.", "見る人は「準備OK」を押す必要はありません。"},
    {"JOIN THE RACE", "レースに出る"},
    {"%s takes a seat", "%s が枠に入りました"},
    {"%s goes to watch", "%s は見る方に回りました"},
    {"LEAVE", "退出"},
    {"CLOSE ROOM", "ルームを閉じる"},
    {"Everyone leaves the room with you.", "全員がルームから出ます。"},
    // Netplay lobby events
    {"Game: %s", "ゲーム：%s"},
    {"%s joined", "%s が参加しました"},
    {"%s left", "%s が退出しました"},
    {"Desync at frame %u", "フレーム %u で同期ずれ"},
    {"Desync at frame %u reported for %s", "フレーム %u で同期ずれ（%s で検出）"},
    {"Connection to the netplay host was lost", "ホストとの接続が切れました"},
    {"Game start was aborted", "ゲームの開始が中止されました"},
    // In-game menu (src/runtime/game_menu_draw.hpp)
    {"Paused", "一時停止中"},
    {"The match keeps going while this menu is open.", "このメニューを開いている間も試合は続きます。"},
    {"Continue", "続ける"},
    {"Back to the launcher", "ランチャーに戻る"},
    {"Back to the lobby", "ロビーに戻る"},
    {"Quit game", "ゲームを終了"},
    {"Back to the launcher?", "ランチャーに戻りますか？"},
    {"Back to the lobby?", "ロビーに戻りますか？"},
    {"Quit the game?", "ゲームを終了しますか？"},
    {"Progress the game hasn't saved will be lost.", "ゲームで保存していない進行状況は失われます。"},
    {"The match ends for every player.", "全員の試合が終了します。"},
    {"No", "いいえ"},
    {"Yes", "はい"},
    {"Accept", "決定"},
    {"Go back", "戻る"},
    {"Quick settings", "クイック設定"},
    {"Changes apply at once and are kept for next time.", "変更はすぐに反映され、次回も保持されます。"},
    {"Change", "変更"},
    {"Higher looks sharper and needs a faster graphics card.", "高いほど鮮明になりますが、より高性能なグラフィックスが必要です。"},
    {"See controls", "操作を見る"},
    {"Take screenshot", "スクリーンショット"},
    {"Taking screenshot...", "スクリーンショットを撮影中..."},
    {"Screenshot saved \xC2\xB7 %d x %d", "スクリーンショットを保存しました \xC2\xB7 %d x %d"},
    {"Couldn't take the screenshot", "スクリーンショットを撮れませんでした"},
    // Keys on the in-game menu's Controls page (src/runtime/game_menu_controls.hpp)
    {"Enter", "Enter"},
    {"Left Shift", "左Shift"},
    {"Right Shift", "右Shift"},
    {"Space", "スペース"},
    {"Left Ctrl", "左Ctrl"},
    {"Backspace", "BackSpace"},
    {"Up arrow", "上矢印"},
    {"Down arrow", "下矢印"},
    {"Left arrow", "左矢印"},
    {"Right arrow", "右矢印"},
    // Screenshots page (tools/launcher_gallery.hpp)
    {"Screenshots", "スクリーンショット"},
    {"Taken with F9 or the in-game menu. Choose one to see it large.", "F9キーまたはゲーム内メニューで撮影したものです。選ぶと大きく表示します。"},
    {"Open folder", "フォルダーを開く"},
    {"Screenshots: %d", "スクリーンショット：%d枚"},
    {"No screenshots yet. Press F9 while playing, or Take screenshot in the in-game menu.", "スクリーンショットはまだありません。プレイ中にF9キーを押すか、ゲーム内メニューの「スクリーンショット」を選んでください。"},
    {"All screenshots", "一覧に戻る"},
    {"Delete", "削除"},
    {"Loading...", "読み込み中..."},
    {"This picture can't be read.", "この画像は読み込めません。"},
    {"< Newer", "< 新しい"},
    {"Older >", "古い >"},
    {"Delete this screenshot?", "このスクリーンショットを削除しますか？"},
    {"It is removed from your computer for good.", "パソコンから完全に削除されます。"},
    {"Couldn't delete it: %s", "削除できませんでした：%s"},
    // Complete save (Game Files, tools/launcher_save.hpp)
    {"COMPLETE SAVE", "完全セーブデータ"},
    {"The whole game completed, with everything unlocked. Your own save is kept, and Restore my save brings it back.", "ゲームを完全にクリアし、すべてを解放したセーブデータです。あなたのセーブデータは別に保存され、「自分のセーブデータに戻す」で元に戻せます。"},
    {"Play once, until the game makes its save, then come back.", "一度ゲームを起動してセーブデータを作成してから、ここに戻ってください。"},
    {"Install complete save", "完全セーブデータをインストール"},
    {"Restore my save", "自分のセーブデータに戻す"},
    {"Install the complete save?", "完全セーブデータをインストールしますか？"},
    {"Your progress is replaced by the complete save. A copy of your save is kept first, and Restore my save brings it back.", "進行状況が完全セーブデータに置き換わります。先にあなたのセーブデータのコピーが保存され、「自分のセーブデータに戻す」で元に戻せます。"},
    {"Install", "インストール"},
    {"Bring your save back?", "セーブデータを元に戻しますか？"},
    {"Your save from before the complete save comes back, in place of the current one.", "完全セーブデータを入れる前のセーブデータが、今のセーブデータの代わりに戻ります。"},
    {"Restore", "元に戻す"},
    {"Complete save installed. Your own save is kept in %s.", "完全セーブデータをインストールしました。あなたのセーブデータは %s に保存されています。"},
    {"Your save couldn't be copied, so nothing changed: %s", "セーブデータをコピーできなかったため、何も変更していません：%s"},
    {"Couldn't write the save: %s", "セーブデータを書き込めませんでした：%s"},
    {"Your save is back.", "セーブデータを元に戻しました。"},
    // Audio (Settings)
    {"AUDIO", "オーディオ"},
    {"Also in the in-game menu's Quick settings.", "ゲーム内メニューのクイック設定でも変更できます。"},
    {"Launcher and lobby music", "ランチャーとロビーの音楽"},
    {"The launcher's music and sounds, the Netplay lobby's music and the in-game menu's sounds.",
     "ランチャーの音楽とサウンド、ネットプレイのロビーの音楽、ゲーム内メニューのサウンドです。"},
    // Window size (Settings)
    {"Window size", "ウィンドウサイズ"},
    {"Automatic", "自動"},
    {"Fits your screen.", "画面に合わせます。"},
    {"The game window's size when it isn't fullscreen. How sharp the game looks is the internal resolution, in Graphics.", "全画面でないときのゲームウィンドウの大きさです。ゲームの鮮明さは「グラフィック」の内部解像度で決まります。"},
    // Screenshots (Settings)
    {"Screenshot resolution", "スクリーンショットの解像度"},
    {"Same as the game", "ゲームと同じ"},
    {"F9 or Take screenshot in the in-game menu. The game is drawn at this resolution just for the picture, never below its own.", "F9 またはゲーム内メニューの「スクリーンショット」で撮影します。撮影の間だけゲームをこの解像度で描画し、ゲームの解像度より低くはなりません。"},
    // Picture effects and the game's volume (Settings and Quick settings)
    {"Visual effect", "映像エフェクト"},
    {"Game volume", "ゲームの音量"},
    {"Drawn over the game's picture. Light enough for integrated graphics.", "ゲームの映像の上に描画されます。内蔵グラフィックスでも動く軽さです。"},
    {"SR-Source starts with its lightest settings, so it runs well on any PC. A higher internal resolution or a visual effect looks better and asks more of the graphics card: raise them while the game keeps 60 FPS (the FPS counter, in Display, shows them).",
     "SR-Sourceは、どのPCでも動くよう、最も軽い設定で始まります。内部解像度を上げたり映像エフェクトを使ったりすると、きれいになりますが、グラフィックスへの要求も大きくなります。ゲームが60 FPSを保てる範囲で上げてください（「画面」のFPSカウンターで確認できます）。"},
    {"The game's picture as it is.", "ゲームの映像をそのまま表示します。"},
    {"Remaster", "リマスター"},
    {"Crisper detail, richer colors, glowing lights and soft shadows in the corners, like a remaster.",
     "ディテールがくっきりし、色が豊かになり、光が輝き、隅にやわらかな影が付きます。リマスターのような見た目です。"},
    {"Anime outline", "アニメ風の輪郭"},
    {"Clean ink lines and flat, bright colors, like an anime. The lines go round everything on screen, not only the characters.",
     "すっきりした線と、平らで鮮やかな色で、アニメのような見た目になります。線はキャラクターだけでなく、画面のすべてに付きます。"},
    {"CRT", "CRT"},
    {"Scanlines and darker corners, like an old TV.", "古いテレビのような走査線と暗い四隅。"},
    // Mods & expansions page
    {"Mods & expansions", "MODと拡張"},
    {"Open Mods & expansions", "「MODと拡張」を開く"},
    {"Mods change the game or add to it when it starts, without touching your copy of it.", "MODはゲームの起動時に内容を変えたり追加したりします。あなたのゲームのコピーは変更しません。"},
    {"INSTALLED MODS", "導入済みのMOD"},
    {"No mods installed yet.", "MODはまだ導入されていません。"},
    {"1 on", "1個有効"},
    {"%d on", "%d個有効"},
    {"Code mods (.mgm), always loaded", "コードのMOD（.mgm）：常に読み込まれます"},
    {"%s can't be used: %s", "%sは使えません：%s"},
    {"Each mod is a folder in this one, with a mod.ini and a files folder, a textures folder, a "
     "patches.ini or several of them; the README says how to make one. In Netplay, every player "
     "needs the same mods on, except texture packs.",
     "MODはこのフォルダーの中のフォルダーで、mod.iniと、filesフォルダー、textures"
     "フォルダー、patches.iniのどれか（いくつでも）が入っています。作り方はREADMEにあります。"
     "ネットプレイでは、全員が同じMODを有効にする必要があります（テクスチャのMODは別です）。"},
    {"Refresh", "再読み込み"},
    {"it has no mod.ini", "mod.iniがありません"},
    {"its mod.ini doesn't say which game it is for (game=RS9E8P, for example)",
     "mod.iniにどのゲーム用か書かれていません（game=RS9E8Pのように）"},
    {"it has no files folder, textures folder or patches.ini",
     "filesフォルダーもtexturesフォルダーもpatches.iniもありません"},
    {"Textures", "テクスチャ"},
    {"Data patches", "データパッチ"},
    {"EXPANSIONS", "拡張コンテンツ"},
    {"PLANNED", "予定"},
    {"Story campaigns, characters, tracks and more, made by the community, without changing the original game files.", "ストーリー、キャラクター、コースなど、コミュニティが作るコンテンツ。元のゲームファイルは変更しません。"},
    {"A long-term goal of the project.", "プロジェクトの長期的な目標です。"},
    {"IN THIS VERSION", "このバージョンの変更"},
    {"License: %s", "ライセンス：%s"},
    // Moving through the launcher with a gamepad
    {"Newer / older", "新しい / 古い"},
};
// clang-format on

// Atomic because the disc extraction and netplay threads translate their
// status messages too, while the menu can change the language.
inline std::atomic<Language>& ActiveLanguage()
{
  static std::atomic<Language> language = Language::English;
  return language;
}

// config.ini's "language" setting ("auto", "en", "es" or "ja") and the
// system's language code (such as "es" from es_VE.UTF-8): "auto" follows the
// system when it is Spanish or Japanese, and English otherwise.
inline Language ResolveLanguage(std::string_view setting, std::string_view system_language)
{
  if (setting == "en")
    return Language::English;
  if (setting == "es")
    return Language::Spanish;
  if (setting == "ja")
    return Language::Japanese;
  if (system_language.starts_with("es"))
    return Language::Spanish;
  if (system_language.starts_with("ja"))
    return Language::Japanese;
  return Language::English;
}

// Each language's code, as config.ini writes it ("en", "es", "ja").
inline const char* LanguageCode(Language language)
{
  switch (language)
  {
  case Language::Spanish:
    return "es";
  case Language::Japanese:
    return "ja";
  case Language::English:
    break;
  }
  return "en";
}

// Each language's own name, as the language menu shows it.
inline const char* LanguageName(Language language)
{
  switch (language)
  {
  case Language::Spanish:
    return "Espa\xC3\xB1ol";
  case Language::Japanese:
    return "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E";  // Nihongo
  case Language::English:
    break;
  }
  return "English";
}

namespace launcher_text_detail
{
template <std::size_t N>
std::unordered_map<std::string_view, const char*> TranslationTable(const Translation (&texts)[N])
{
  std::unordered_map<std::string_view, const char*> table;
  for (const Translation& entry : texts)
    table.emplace(entry.english, entry.translated);
  return table;
}
}  // namespace launcher_text_detail

inline const char* Tr(const char* english)
{
  const Language language = ActiveLanguage();
  if (language == Language::English)
    return english;
  static const auto spanish = launcher_text_detail::TranslationTable(SPANISH_TEXTS);
  static const auto japanese = launcher_text_detail::TranslationTable(JAPANESE_TEXTS);
  const auto& table = language == Language::Japanese ? japanese : spanish;
  const auto found = table.find(english);
  return found != table.end() ? found->second : english;
}

// For a text built at run time, such as FormatTimePlayed()'s: translated when
// it is one of the marked texts, unchanged otherwise ("12 h 34 min").
inline std::string Tr(const std::string& english)
{
  return Tr(english.c_str());
}

// printf-style formatting into a std::string, for translated texts with
// values in them: Format(Tr("Mods go in %s"), folder.c_str()).
#if defined(__GNUC__)
__attribute__((format(printf, 1, 2)))
#endif
inline std::string
Format(const char* format, ...)
{
  va_list arguments;
  va_start(arguments, format);
  va_list copy;
  va_copy(copy, arguments);
  const int size = std::vsnprintf(nullptr, 0, format, copy);
  va_end(copy);
  std::string text(size > 0 ? static_cast<std::size_t>(size) : 0, '\0');
  if (size > 0)
    std::vsnprintf(text.data(), text.size() + 1, format, arguments);
  va_end(arguments);
  return text;
}
}  // namespace moderngekko::frontend
