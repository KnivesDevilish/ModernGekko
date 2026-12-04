cmake_minimum_required(VERSION 3.20)
if(APPLE)
    project(ModernGekko LANGUAGES C CXX OBJCXX)
else()
    project(ModernGekko LANGUAGES C CXX)
endif()

include(CTest)
include(CheckIncludeFileCXX)

if(WIN32)
    set(MODERNGEKKO_DYNAMIC_MODULES_DEFAULT ON)
else()
    check_include_file_cxx(dlfcn.h MODERNGEKKO_HAS_DLFCN)
    set(MODERNGEKKO_DYNAMIC_MODULES_DEFAULT ${MODERNGEKKO_HAS_DLFCN})
endif()
option(MODERNGEKKO_ENABLE_DYNAMIC_MODULES
       "Load game modules through the host dynamic-library API"
       ${MODERNGEKKO_DYNAMIC_MODULES_DEFAULT})

option(MODERNGEKKO_ENABLE_DOLPHIN_RUNTIME
       "Build the RecompCore/Dolphin production chassis" ON)
option(MODERNGEKKO_ENABLE_DOLPHIN_TESTS
       "Build the imported Dolphin unit-test targets" OFF)
option(MODERNGEKKO_ENABLE_DISC_TOOL
       "Build Dolphin's disc conversion and verification tool" OFF)
set(MODERNGEKKO_FRONTEND_NAME "ModernGekko" CACHE STRING
    "Branded frontend display name")
set(MODERNGEKKO_LAUNCHER_OUTPUT_NAME "ModernGekko" CACHE STRING
    "Launcher executable filename without a platform suffix")
set(MODERNGEKKO_RUNNER_OUTPUT_NAME "moderngekko-run" CACHE STRING
    "Runner executable filename without a platform suffix")
# Screenshots are named <this>_0001.png and on (the game's disc ID when
# empty), in ScreenShots/<disc ID>/ of the user directory.
set(MODERNGEKKO_SCREENSHOT_NAME "" CACHE STRING
    "What screenshots' file names start with, such as SR-Source")
set(MODERNGEKKO_USER_DIRECTORY_NAME "moderngekko" CACHE STRING
    "Frontend user directory name")
# The user directory's earlier names, as name;name: when the launcher opens
# and its own folder isn't there yet, it moves the first of them that is to
# its place (tools/launcher_user_folder.hpp), so the players of a renamed
# project keep their settings, saves and games.
set(MODERNGEKKO_PREVIOUS_USER_DIRECTORY_NAMES "" CACHE STRING
    "Earlier user directory names the launcher moves to the current one (name;name)")
string(REPLACE ";" "|" MODERNGEKKO_PREVIOUS_USER_DIRECTORY_NAMES_DEFINITION
       "${MODERNGEKKO_PREVIOUS_USER_DIRECTORY_NAMES}")
# The launcher window's title (the frontend name when empty), also what the
# Windows launcher says it is in its details and the Task Manager.
set(MODERNGEKKO_LAUNCHER_TITLE "" CACHE STRING
    "Launcher window title (the frontend name when empty)")
# Who makes the build, in the Windows executables' details and on the
# launcher's opening ("Developed by ...").
set(MODERNGEKKO_PUBLISHER "" CACHE STRING
    "Publisher in the Windows executables' details (Properties > Details)")
set(MODERNGEKKO_REQUIRED_DISC_ID "" CACHE STRING
    "Required six-character disc ID for branded builds")
# A branded build that plays more than one game lists them all, the main one
# (MODERNGEKKO_REQUIRED_DISC_ID) first, as ID=Title;ID=Title: Game Files
# extracts any of them and PLAY asks which one to start, each window titled
# after its game (tools/launcher_games.hpp). Empty: the required game alone.
set(MODERNGEKKO_GAMES "" CACHE STRING
    "Games a branded build plays, as ID=Title;ID=Title (main game first)")
string(REPLACE ";" "|" MODERNGEKKO_GAMES_DEFINITION "${MODERNGEKKO_GAMES}")
set(MODERNGEKKO_REQUIRED_DOL_SHA256 "" CACHE STRING
    "Required extracted main DOL SHA-256")
set(MODERNGEKKO_REQUIRED_REL_SHA256 "" CACHE STRING
    "Required extracted main REL SHA-256")
set(MODERNGEKKO_REQUIRED_ASSETS_SHA256 "" CACHE STRING
    "Required extracted files tree SHA-256")
set(MODERNGEKKO_DEFAULT_WINDOW_TITLE "" CACHE STRING
    "Fixed game window title for branded builds")
option(MODERNGEKKO_PORTABLE_DEFAULT_GAME
       "Read and write default-game.txt beside branded executables" OFF)
option(MODERNGEKKO_GAMECUBE_CONTROLLERS
       "Generate GameCube controller profiles instead of Wii Remote profiles" OFF)
# OFF takes savestates out for the player: the game window's savestate keys
# (F1-F8, Shift+F1-F8, F11, F12; F1 and the File menu on Windows, in
# src/platform/) and the PLAY page's "Start from savestate" choice. The
# runner's --load-state and the automation's savestates stay, for testing.
option(MODERNGEKKO_SAVESTATES
       "Savestate keys in the game window and the launcher's savestate choice" ON)
# OFF takes the File and View menu bar off the Windows game window
# (src/platform/PlatformWin32.cpp); its keys (F10, F11, Alt+Enter) stay.
option(MODERNGEKKO_WINDOW_MENU
       "File and View menu bar on the Windows game window" ON)
set(MODERNGEKKO_LOG_FILENAME "ModernGekko.log" CACHE STRING
    "Runner log filename")
set(MODERNGEKKO_DISC_PREPARER_OUTPUT_NAME "" CACHE STRING
    "Optional adjacent disc preparation executable")
set(MODERNGEKKO_DOL_PATCH_MANIFEST "" CACHE FILEPATH
    "Optional expected-word DOL patch manifest bundled with the frontend")
set(MODERNGEKKO_GAME_SETTINGS_OVERRIDE "" CACHE STRING
    "Optional game INIs (;-separated), each copied over the bundled Dolphin settings of the same name")
set(MODERNGEKKO_ACCEPTED_SOURCE_DISC_ID "" CACHE STRING
    "Source disc ID accepted by the optional disc preparer")
set(MODERNGEKKO_LAUNCHER_BANNER "" CACHE FILEPATH
    "Optional PNG shown at the top of the launcher's Play page")
# A folder with the PLAY page's banner in layers, that move: layout.txt and its
# pictures (tools/launcher_banner_layout.hpp), copied to Resources/banner.
# With it the page shows it instead of MODERNGEKKO_LAUNCHER_BANNER, which
# stays as the banner when the layers can't be drawn.
set(MODERNGEKKO_LAUNCHER_BANNER_LAYERS "" CACHE PATH
    "Optional folder with the Play page's banner in layers (layout.txt and its PNGs)")
# A folder with the launcher's title screen and the scene behind its pages:
# layout.txt, its pictures and its sound (tools/launcher_title_layout.hpp),
# copied to Resources/title. With it the launcher opens on the title screen
# instead of its splash, and the scene takes MODERNGEKKO_LAUNCHER_BACKGROUND's
# place.
set(MODERNGEKKO_LAUNCHER_TITLE_SCREEN "" CACHE PATH
    "Optional folder with the launcher's title screen (layout.txt, its PNGs and sound)")
# A folder with the Controls page's drawings (pad-xbox.png, pad-playstation.png
# and keyboard.png), copied to Resources/controls. The positions of their
# buttons and keys are in tools/moderngekko_launcher.cpp.
set(MODERNGEKKO_LAUNCHER_CONTROLS_ART "" CACHE PATH
    "Optional folder with the Controls page's gamepad and keyboard drawings")
set(MODERNGEKKO_LAUNCHER_MODS_ART "" CACHE FILEPATH
    "Optional PNG shown in the EXPANSIONS panel of the launcher's Mods & expansions page")
set(MODERNGEKKO_LOBBY_ART "" CACHE FILEPATH
    "Optional portrait PNG shown on the left of the Netplay lobby")
set(MODERNGEKKO_APP_ICON "" CACHE FILEPATH
    "Optional square PNG: the icon of the launcher's, the lobby's and the game's windows")
set(MODERNGEKKO_APP_ICON_ICO "" CACHE FILEPATH
    "Optional .ico built into the Windows executables (their icon in Explorer and the taskbar)")
set(MODERNGEKKO_LAUNCHER_BACKGROUND "" CACHE FILEPATH
    "Optional picture behind the launcher's pages")
set(MODERNGEKKO_LAUNCHER_MUSIC "" CACHE FILEPATH
    "Optional Ogg Vorbis (.ogg) or MP3 that loops while the launcher is open")
set(MODERNGEKKO_LOBBY_MUSIC "" CACHE FILEPATH
    "Optional Ogg Vorbis (.ogg) or MP3 that loops while the Netplay lobby is open")
set(MODERNGEKKO_LOBBY_BACKGROUND "" CACHE FILEPATH
    "Optional picture behind the Netplay lobby")
# A folder with the lobby's background in layers, that move: layout.txt and its
# pictures, as the PLAY banner's (tools/launcher_banner_layout.hpp), copied to
# Resources/lobby-background. With it the lobby shows it, with the lobby on a
# dark card beside its left part, instead of MODERNGEKKO_LOBBY_BACKGROUND.
set(MODERNGEKKO_LOBBY_BACKGROUND_LAYERS "" CACHE PATH
    "Optional folder with the Netplay lobby's background in layers (layout.txt and its PNGs)")
set(MODERNGEKKO_LAUNCHER_PATCH_NOTES "" CACHE FILEPATH
    "Optional UTF-8 text shown in the PLAY page's PATCH NOTES panel")
# A folder with borders.txt and its pictures (format in tools/game_borders.hpp):
# the borders the launcher offers in Settings and the runtime draws beside a
# 4:3 game on a wide screen.
set(MODERNGEKKO_GAME_BORDERS "" CACHE PATH
    "Optional folder with the pictures shown beside a 4:3 game")
# The game selection screen that PLAY opens in a build with more than one
# game (MODERNGEKKO_GAMES): a folder with its layout.txt, pictures and font
# (tools/launcher_game_select_layout.hpp), copied to Resources/game-select.
# Its layout.txt can also name each game's intro, parts of a video in the
# player's own extracted game, played with tools/third_party/pl_mpeg.h.
# Without it, PLAY asks with plain buttons.
set(MODERNGEKKO_GAME_SELECT "" CACHE PATH
    "Folder with the game selection screen's layout.txt, pictures and font")
# A folder with a Wii game's save files, the game finished at 100%, without
# the save's banner.bin, which is the game's own art (tools/launcher_save.hpp):
# the launcher's Game Files page installs them over the player's save, keeping
# a copy of it. Another game's complete save goes in a folder named after its
# disc ID (a GameCube game's: its .gci files, the picture and icon blanked).
# Needs MODERNGEKKO_REQUIRED_DISC_ID.
set(MODERNGEKKO_COMPLETE_SAVE "" CACHE PATH
    "Optional folder with a complete save the launcher can install")
# With both set, the launcher shows its version and looks on GitHub for a
# newer published release (tools/launcher_update.hpp).
set(MODERNGEKKO_FRONTEND_VERSION "" CACHE STRING
    "Version of the game's launcher, such as 0.1.0")
# The build's name, shown small in a corner of the launcher's title screen
# beside the version, such as 261128.5b2be4b (the day and the commit).
set(MODERNGEKKO_BUILD_ID "" CACHE STRING
    "Optional name of the build, shown on the launcher's title screen")
set(MODERNGEKKO_UPDATE_REPOSITORY "" CACHE STRING
    "GitHub repository whose releases the launcher checks, such as Owner/Name")

# Puts an optional image in Resources/ next to an executable, as <name>. It is
# copied on every build of that executable, so a changed image is picked up,
# and a missing one only warns (cmake/CopyOptionalResource.cmake).
function(moderngekko_add_resource target source name)
    if(NOT source)
        return()
    endif()
    string(MAKE_C_IDENTIFIER "${target}_resource_${name}" _copy_target)
    add_custom_target(${_copy_target}
        COMMAND "${CMAKE_COMMAND}"
                "-DSOURCE=${source}"
                "-DDESTINATION=$<TARGET_FILE_DIR:${target}>/Resources/${name}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CopyOptionalResource.cmake"
        COMMENT "Copying ${name} into Resources/"
        VERBATIM)
    add_dependencies(${target} ${_copy_target})
endfunction()

# Same for a folder, as Resources/<name>/: the copy follows the folder, a file
# taken out of it is taken out of the copy (cmake/CopyOptionalResourceFolder.cmake).
function(moderngekko_add_resource_folder target source name)
    if(NOT source)
        return()
    endif()
    string(MAKE_C_IDENTIFIER "${target}_resource_folder_${name}" _copy_target)
    add_custom_target(${_copy_target}
        COMMAND "${CMAKE_COMMAND}"
                "-DSOURCE=${source}"
                "-DDESTINATION=$<TARGET_FILE_DIR:${target}>/Resources/${name}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CopyOptionalResourceFolder.cmake"
        COMMENT "Copying ${name}/ into Resources/"
        VERBATIM)
    add_dependencies(${target} ${_copy_target})
endfunction()

# The name a music file gets in Resources/: <base>.ogg for an Ogg Vorbis
# file, <base>.mp3 otherwise (tools/launcher_music.cpp reads both).
function(moderngekko_music_name out source base)
    get_filename_component(_extension "${source}" LAST_EXT)
    string(TOLOWER "${_extension}" _extension)
    if(_extension STREQUAL ".ogg")
        set(${out} "${base}.ogg" PARENT_SCOPE)
    else()
        set(${out} "${base}.mp3" PARENT_SCOPE)
    endif()
endfunction()

# The launcher's and the lobby's music (tools/launcher_music.cpp). The SDL
# that Dolphin builds has no audio, so the music plays through cubeb,
# Dolphin's own audio library, when Dolphin is built with it (Windows and
# macOS, see ENABLE_CUBEB below), and otherwise on Linux straight to the sound
# server through PulseAudio's simple API (libpulse-simple, which PipeWire
# systems have too). With neither, the music is left out.
function(moderngekko_use_music_output target)
    if(TARGET cubeb::cubeb)
        target_link_libraries(${target} PRIVATE cubeb::cubeb)
        target_compile_definitions(${target} PRIVATE MODERNGEKKO_HAS_CUBEB)
        message(STATUS "${target}: music through cubeb")
        return()
    elseif(TARGET cubeb)
        target_link_libraries(${target} PRIVATE cubeb)
        target_compile_definitions(${target} PRIVATE MODERNGEKKO_HAS_CUBEB)
        message(STATUS "${target}: music through cubeb")
        return()
    endif()
    if(UNIX AND NOT APPLE AND NOT TARGET PkgConfig::MODERNGEKKO_PULSE_SIMPLE)
        find_package(PkgConfig QUIET)
        if(PKG_CONFIG_FOUND)
            pkg_check_modules(MODERNGEKKO_PULSE_SIMPLE QUIET IMPORTED_TARGET GLOBAL
                              libpulse-simple)
        endif()
    endif()
    if(TARGET PkgConfig::MODERNGEKKO_PULSE_SIMPLE)
        target_link_libraries(${target} PRIVATE PkgConfig::MODERNGEKKO_PULSE_SIMPLE)
        target_compile_definitions(${target} PRIVATE MODERNGEKKO_HAS_PULSE_SIMPLE)
        message(STATUS "${target}: music through PulseAudio")
    else()
        message(STATUS "${target}: no cubeb and no libpulse-simple, so no music")
    endif()
endfunction()

option(MODERNGEKKO_USER_DIRECTORY_IN_DOCUMENTS
       "Place the branded user directory in Documents" OFF)
set(MODERNGEKKO_FRONTEND_SDK "" CACHE PATH
    "Optional non-root sysroot containing X11 and audio development packages")

if(MODERNGEKKO_FRONTEND_SDK)
    set(_moderngekko_sdk_usr "${MODERNGEKKO_FRONTEND_SDK}/usr")
    set(_moderngekko_sdk_lib "${_moderngekko_sdk_usr}/lib/${CMAKE_LIBRARY_ARCHITECTURE}")
    if(NOT IS_DIRECTORY "${_moderngekko_sdk_usr}/include" OR
       NOT IS_DIRECTORY "${_moderngekko_sdk_lib}")
        message(FATAL_ERROR
            "MODERNGEKKO_FRONTEND_SDK is not a usable sysroot: ${MODERNGEKKO_FRONTEND_SDK}")
    endif()

    list(PREPEND CMAKE_PREFIX_PATH "${_moderngekko_sdk_usr}")
    list(PREPEND CMAKE_INCLUDE_PATH "${_moderngekko_sdk_usr}/include")
    list(PREPEND CMAKE_LIBRARY_PATH "${_moderngekko_sdk_lib}")
    link_directories("${_moderngekko_sdk_lib}")

    set(_moderngekko_pkgconfig
        "${_moderngekko_sdk_lib}/pkgconfig:${_moderngekko_sdk_usr}/share/pkgconfig")
    if(DEFINED ENV{PKG_CONFIG_PATH} AND NOT "$ENV{PKG_CONFIG_PATH}" STREQUAL "")
        string(APPEND _moderngekko_pkgconfig ":$ENV{PKG_CONFIG_PATH}")
    endif()
    set(ENV{PKG_CONFIG_PATH} "${_moderngekko_pkgconfig}")
    set(ENV{PKG_CONFIG_SYSROOT_DIR} "${MODERNGEKKO_FRONTEND_SDK}")

    # FindALSA does not use pkg-config on all supported CMake releases.
    if(EXISTS "${_moderngekko_sdk_lib}/libasound.so")
        set(ALSA_INCLUDE_DIR "${_moderngekko_sdk_usr}/include" CACHE PATH "" FORCE)
        set(ALSA_LIBRARY "${_moderngekko_sdk_lib}/libasound.so" CACHE FILEPATH "" FORCE)
    endif()
endif()

if(MODERNGEKKO_ENABLE_DOLPHIN_RUNTIME)
    set(MODERNGEKKO_ENABLE_IMGUI_LAUNCHER ON CACHE BOOL "" FORCE)
    set(ENABLE_QT OFF CACHE BOOL "" FORCE)
    set(ENABLE_NOGUI OFF CACHE BOOL "" FORCE)
    set(ENABLE_CLI_TOOL ${MODERNGEKKO_ENABLE_DISC_TOOL} CACHE BOOL "" FORCE)
    set(ENABLE_TESTS ${MODERNGEKKO_ENABLE_DOLPHIN_TESTS} CACHE BOOL "" FORCE)
    set(ENABLE_AUTOUPDATE OFF CACHE BOOL "" FORCE)
    set(ENABLE_ANALYTICS OFF CACHE BOOL "" FORCE)
    set(USE_RETRO_ACHIEVEMENTS OFF CACHE BOOL "" FORCE)
    set(USE_DISCORD_PRESENCE OFF CACHE BOOL "" FORCE)
    set(USE_MGBA OFF CACHE BOOL "" FORCE)
    # UPnP: the Netplay host asks its router to open the room's UDP port
    # (tools/netplay_router.cpp), with the vendored Dolphin's own miniupnpc,
    # when that submodule is there; without it, Netplay just doesn't ask.
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/Externals/miniupnpc/miniupnp/miniupnpc/CMakeLists.txt")
        set(USE_UPNP ON CACHE BOOL "" FORCE)
        set(USE_SYSTEM_MINIUPNPC OFF CACHE BOOL "" FORCE)
    else()
        set(USE_UPNP OFF CACHE BOOL "" FORCE)
    endif()
    set(ENCODE_FRAMEDUMPS OFF CACHE BOOL "" FORCE)
    set(ENABLE_LLVM OFF CACHE BOOL "" FORCE)
    # Cubeb is Dolphin's only audio backend on macOS
    if(APPLE OR WIN32)
        set(ENABLE_CUBEB ON CACHE BOOL "" FORCE)
    else()
        set(ENABLE_CUBEB OFF CACHE BOOL "" FORCE)
    endif()
    set(ENABLE_HWDB OFF CACHE BOOL "" FORCE)
    set(ENABLE_EVDEV OFF CACHE BOOL "" FORCE)
    set(ENABLE_WAYLAND ON CACHE BOOL "" FORCE)
    # On Linux, Dolphin opens OpenGL only through EGL (in an X11 window too):
    # without it the OpenGL backend can't start there. Not used elsewhere.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(ENABLE_EGL ON CACHE BOOL "" FORCE)
    else()
        set(ENABLE_EGL OFF CACHE BOOL "" FORCE)
    endif()
    set(USE_SYSTEM_SDL3 OFF CACHE BOOL "" FORCE)
    # SDL bundles its own copy of the macOS hidapi backend
    if(APPLE)
        set(SDL_HIDAPI OFF CACHE BOOL "" FORCE)
    endif()
    set(LINUX_LOCAL_DEV ON CACHE BOOL "" FORCE)
    set(DISTRIBUTOR "ModernGekko" CACHE STRING "" FORCE)
    add_subdirectory(vendor/dolphin EXCLUDE_FROM_ALL)
    add_library(moderngekko_gxruntime_core STATIC
        vendor/dolphin/GXRuntime/src/core/cpu_exception.c)
    target_include_directories(moderngekko_gxruntime_core PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/GXRuntime/include")
    target_link_libraries(core PRIVATE moderngekko_gxruntime_core)
    target_include_directories(core PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/GXRuntime/include")
    if(MODERNGEKKO_FRONTEND_SDK)
        # These two imported targets historically rely on X11 headers living
        # in the compiler's default /usr/include search path.
        target_include_directories(common SYSTEM PRIVATE "${_moderngekko_sdk_usr}/include")
        if(TARGET videovulkan)
            target_include_directories(videovulkan SYSTEM PRIVATE
                "${_moderngekko_sdk_usr}/include")
        endif()
    endif()
else()
    set(FMT_INSTALL OFF CACHE BOOL "" FORCE)
    set(FMT_TEST OFF CACHE BOOL "" FORCE)
    add_subdirectory(vendor/fmt/fmt EXCLUDE_FROM_ALL)
endif()

if(BUILD_TESTING)
    add_subdirectory(vendor/dolphin/DolRecomp)
else()
    add_subdirectory(vendor/dolphin/DolRecomp EXCLUDE_FROM_ALL)
endif()

add_library(moderngekko_abi INTERFACE)
add_library(ModernGekko::ABI ALIAS moderngekko_abi)

target_include_directories(moderngekko_abi
    INTERFACE
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:include>"
)

add_library(moderngekko_legacy STATIC
    src/audio/audio_system.cpp
    src/hardware/mmio_bus.cpp
    src/hardware/disc_interface.cpp
    src/hardware/processor_interface.cpp
    src/gpu/gx_command_processor.cpp
    src/gpu/gx_state_backend.cpp
    src/gpu/gx_vertex_loader.cpp
    src/gpu/gx_texture_decoder.cpp
    src/gpu/gx_pipeline.cpp
    src/input/controller.cpp
    src/memory/address_space.cpp
    src/runtime/module.cpp
    src/runtime/module_loader.cpp
    src/runtime/mod_loader.cpp
    src/runtime/game.cpp
    src/runtime/legacy_runtime.cpp
    src/timing/event_scheduler.cpp
    vendor/dolphin_legacy/Core/Boot/BootMemory.cpp
    vendor/dolphin_legacy/Core/Boot/DolReader.cpp
    vendor/dolphin_legacy/Core/PowerPC/Interpreter/IntegerBranch.cpp
    vendor/dolphin_legacy/Core/PowerPC/ConditionRegister.cpp
)
add_library(ModernGekko::LegacyRuntime ALIAS moderngekko_legacy)

add_library(moderngekko STATIC
    src/runtime/module.cpp
    src/runtime/module_loader.cpp
    src/runtime/mod_loader.cpp
    src/runtime/game.cpp
)
add_library(ModernGekko::Runtime ALIAS moderngekko)

add_library(moderngekko_dolphin_video STATIC
    src/gpu/dolphin_video_host.cpp
    src/gpu/dolphin_shader_compiler.cpp
    vendor/dolphin_legacy/VideoCommon/BPMemory.cpp
    vendor/dolphin_legacy/VideoCommon/XFMemory.cpp
    vendor/dolphin_legacy/VideoCommon/ShaderGenCommon.cpp
    vendor/dolphin_legacy/VideoCommon/LightingShaderGen.cpp
    vendor/dolphin_legacy/VideoCommon/PixelShaderGen.cpp
    vendor/dolphin_legacy/VideoCommon/VertexShaderGen.cpp
    vendor/dolphin_legacy/VideoCommon/GeometryShaderGen.cpp
    vendor/dolphin_legacy/VideoCommon/DriverDetails.cpp
    vendor/dolphin_legacy/VideoCommon/UberShaderCommon.cpp
    vendor/dolphin_legacy/VideoCommon/UberShaderPixel.cpp
    vendor/dolphin_legacy/VideoCommon/UberShaderVertex.cpp
)
if(APPLE)
    target_sources(moderngekko_dolphin_video PRIVATE
        vendor/dolphin_legacy/Common/CommonFuncsObjC.mm)
    target_link_libraries(moderngekko_dolphin_video PUBLIC "-framework Foundation")
endif()
add_library(ModernGekko::DolphinVideo ALIAS moderngekko_dolphin_video)
set_target_properties(moderngekko_dolphin_video PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_compile_features(moderngekko_dolphin_video PUBLIC cxx_std_23)
if(MSVC)
    target_compile_options(moderngekko_dolphin_video PUBLIC /Zc:preprocessor)
    target_compile_definitions(moderngekko_dolphin_video PUBLIC UNICODE _UNICODE)
    target_compile_definitions(moderngekko PUBLIC UNICODE _UNICODE)
endif()
target_include_directories(moderngekko_dolphin_video
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
           "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin_legacy"
           "${CMAKE_CURRENT_SOURCE_DIR}/vendor/picojson"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/dolphin_shims"
)
target_link_libraries(moderngekko_dolphin_video PUBLIC fmt::fmt)

target_link_libraries(moderngekko_legacy PUBLIC ModernGekko::ABI fmt::fmt)
target_compile_features(moderngekko_legacy PUBLIC cxx_std_23)
target_include_directories(moderngekko_legacy PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin_legacy"
    "${CMAKE_CURRENT_SOURCE_DIR}/tools")

target_link_libraries(moderngekko PUBLIC ModernGekko::ABI PRIVATE fmt::fmt)
# tools/text_paths.hpp: how paths become text and back (UTF-8 on every system).
target_include_directories(moderngekko PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tools")
if(MODERNGEKKO_ENABLE_DOLPHIN_RUNTIME)
    target_sources(moderngekko PRIVATE
        src/runtime/dolphin_runtime.cpp
        src/runtime/game_border.cpp
        src/runtime/game_menu.cpp
        src/runtime/screenshot.cpp
        src/runtime/memory_snapshot.cpp
        src/runtime/memory_watch.cpp
        src/runtime/mod_sounds.cpp
        src/runtime/mod_hud.cpp
        tools/automation_protocol.cpp
        vendor/dolphin/Source/Core/DolphinNoGUI/Platform.cpp
        vendor/dolphin/Source/Core/DolphinNoGUI/PlatformHeadless.cpp
    )
    # The game windows of Windows, X11 and Wayland are this fork's copies
    # (src/platform/), which keep the savestate keys only with this ON.
    target_compile_definitions(moderngekko PRIVATE
        MODERNGEKKO_SAVESTATES=$<BOOL:${MODERNGEKKO_SAVESTATES}>
        MODERNGEKKO_WINDOW_MENU=$<BOOL:${MODERNGEKKO_WINDOW_MENU}>)
    if(APPLE AND NOT MODERNGEKKO_SAVESTATES)
        message(WARNING "MODERNGEKKO_SAVESTATES is OFF, but the macOS game window "
                        "(vendor/dolphin's PlatformMacos.mm) keeps its savestate menu")
    endif()
    if(NOT ANDROID)
        target_sources(moderngekko PRIVATE
            vendor/dolphin/Source/Core/InputCommon/ControllerInterface/Touch/InputOverrider.cpp)
    endif()
    target_include_directories(moderngekko PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    if(WIN32)
        target_sources(moderngekko PRIVATE
            src/platform/PlatformWin32.cpp)
        target_link_libraries(moderngekko PRIVATE dwmapi)
    endif()
    if(APPLE)
        # Dolphin's windowed backend for macOS
        target_sources(moderngekko PRIVATE
            vendor/dolphin/Source/Core/DolphinNoGUI/PlatformMacos.mm)
        set_source_files_properties(
            vendor/dolphin/Source/Core/DolphinNoGUI/PlatformMacos.mm
            PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
        target_link_libraries(moderngekko PRIVATE
            "${APPKIT_LIBRARY}" "${COREFOUNDATION_LIBRARY}" "${IOK_LIBRARY}")
        target_compile_definitions(moderngekko PRIVATE MODERNGEKKO_HAVE_COCOA=1)
    endif()
    target_include_directories(moderngekko PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/GXRuntime/include")
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        target_compile_definitions(moderngekko PRIVATE _ARCH_64=1)
    else()
        target_compile_definitions(moderngekko PRIVATE _ARCH_32=1)
    endif()
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x64|x86_64|amd64|AMD64")
        target_compile_definitions(moderngekko PRIVATE _M_X86_64=1)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
        target_compile_definitions(moderngekko PRIVATE _M_ARM_64=1)
    else()
        target_compile_definitions(moderngekko PRIVATE _M_GENERIC=1)
    endif()
    # imgui: the 4:3 borders are drawn on Dolphin's on-screen UI
    # (src/runtime/game_border.cpp).
    target_link_libraries(moderngekko PRIVATE core uicommon imgui)
    # The game's volume on Linux, where Dolphin plays through its PulseAudio
    # backend, which ignores Dolphin's volume (src/runtime/pulse_volume.hpp).
    if(UNIX AND NOT APPLE)
        find_package(PkgConfig QUIET)
        if(PKG_CONFIG_FOUND)
            pkg_check_modules(MODERNGEKKO_PULSE QUIET IMPORTED_TARGET GLOBAL libpulse)
        endif()
        if(TARGET PkgConfig::MODERNGEKKO_PULSE)
            target_sources(moderngekko PRIVATE src/runtime/pulse_volume.cpp)
            target_link_libraries(moderngekko PRIVATE PkgConfig::MODERNGEKKO_PULSE)
            target_compile_definitions(moderngekko PRIVATE MODERNGEKKO_HAS_PULSE=1)
        else()
            message(WARNING "libpulse not found: the game volume setting won't change "
                            "the game's sound through Dolphin's PulseAudio backend")
        endif()
    endif()
    if(TARGET PkgConfig::X11)
        target_sources(moderngekko PRIVATE
            src/platform/PlatformX11.cpp)
        target_link_libraries(moderngekko PRIVATE PkgConfig::X11)
        if(TARGET PkgConfig::XRANDR)
            target_link_libraries(moderngekko PRIVATE PkgConfig::XRANDR)
            target_compile_definitions(moderngekko PRIVATE HAVE_XRANDR=1)
        endif()
        target_compile_definitions(moderngekko PRIVATE HAVE_X11=1)
    endif()
    if(TARGET PkgConfig::WAYLAND)
        find_program(MODERNGEKKO_WAYLAND_SCANNER wayland-scanner
            HINTS "${_moderngekko_sdk_usr}/bin" REQUIRED)
        find_file(MODERNGEKKO_XDG_SHELL_XML xdg-shell.xml
            HINTS "${_moderngekko_sdk_usr}/share/wayland-protocols/stable/xdg-shell"
                  "/usr/share/wayland-protocols/stable/xdg-shell"
            REQUIRED)
        find_file(MODERNGEKKO_XDG_DECORATION_XML xdg-decoration-unstable-v1.xml
            HINTS "${_moderngekko_sdk_usr}/share/wayland-protocols/unstable/xdg-decoration"
                  "/usr/share/wayland-protocols/unstable/xdg-decoration"
            REQUIRED)
        find_file(MODERNGEKKO_IDLE_INHIBIT_XML idle-inhibit-unstable-v1.xml
            HINTS "${_moderngekko_sdk_usr}/share/wayland-protocols/unstable/idle-inhibit"
                  "/usr/share/wayland-protocols/unstable/idle-inhibit"
            REQUIRED)
        find_library(MODERNGEKKO_WAYLAND_CURSOR_LIBRARY wayland-cursor
            HINTS "${_moderngekko_sdk_lib}" REQUIRED)
        find_library(MODERNGEKKO_XKBCOMMON_LIBRARY xkbcommon
            HINTS "${_moderngekko_sdk_lib}" REQUIRED)
        set(_moderngekko_wayland_generated
            "${CMAKE_CURRENT_BINARY_DIR}/generated/wayland")
        set(_moderngekko_xdg_header
            "${_moderngekko_wayland_generated}/xdg-shell-client-protocol.h")
        set(_moderngekko_xdg_code
            "${_moderngekko_wayland_generated}/xdg-shell-protocol.c")
        set(_moderngekko_decoration_header
            "${_moderngekko_wayland_generated}/xdg-decoration-client-protocol.h")
        set(_moderngekko_decoration_code
            "${_moderngekko_wayland_generated}/xdg-decoration-protocol.c")
        set(_moderngekko_idle_inhibit_header
            "${_moderngekko_wayland_generated}/idle-inhibit-unstable-v1-client-protocol.h")
        set(_moderngekko_idle_inhibit_code
            "${_moderngekko_wayland_generated}/idle-inhibit-unstable-v1-protocol.c")
        add_custom_command(
            OUTPUT "${_moderngekko_xdg_header}" "${_moderngekko_xdg_code}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory
                    "${_moderngekko_wayland_generated}"
            COMMAND "${MODERNGEKKO_WAYLAND_SCANNER}" client-header
                    "${MODERNGEKKO_XDG_SHELL_XML}" "${_moderngekko_xdg_header}"
            COMMAND "${MODERNGEKKO_WAYLAND_SCANNER}" private-code
                    "${MODERNGEKKO_XDG_SHELL_XML}" "${_moderngekko_xdg_code}"
            DEPENDS "${MODERNGEKKO_XDG_SHELL_XML}"
            VERBATIM)
        add_custom_command(
            OUTPUT "${_moderngekko_decoration_header}" "${_moderngekko_decoration_code}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory
                    "${_moderngekko_wayland_generated}"
            COMMAND "${MODERNGEKKO_WAYLAND_SCANNER}" client-header
                    "${MODERNGEKKO_XDG_DECORATION_XML}" "${_moderngekko_decoration_header}"
            COMMAND "${MODERNGEKKO_WAYLAND_SCANNER}" private-code
                    "${MODERNGEKKO_XDG_DECORATION_XML}" "${_moderngekko_decoration_code}"
            DEPENDS "${MODERNGEKKO_XDG_DECORATION_XML}"
            VERBATIM)
        add_custom_command(
            OUTPUT "${_moderngekko_idle_inhibit_header}" "${_moderngekko_idle_inhibit_code}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory
                    "${_moderngekko_wayland_generated}"
            COMMAND "${MODERNGEKKO_WAYLAND_SCANNER}" client-header
                    "${MODERNGEKKO_IDLE_INHIBIT_XML}" "${_moderngekko_idle_inhibit_header}"
            COMMAND "${MODERNGEKKO_WAYLAND_SCANNER}" private-code
                    "${MODERNGEKKO_IDLE_INHIBIT_XML}" "${_moderngekko_idle_inhibit_code}"
            DEPENDS "${MODERNGEKKO_IDLE_INHIBIT_XML}"
            VERBATIM)
        target_sources(moderngekko PRIVATE
            src/platform/PlatformWayland.cpp
            "${_moderngekko_xdg_code}"
            "${_moderngekko_decoration_code}"
            "${_moderngekko_idle_inhibit_code}")
        target_include_directories(moderngekko PRIVATE
            "${_moderngekko_wayland_generated}")
        if(MODERNGEKKO_FRONTEND_SDK)
            target_link_libraries(moderngekko PRIVATE
                "${_moderngekko_sdk_lib}/libwayland-client.so")
        else()
            target_link_libraries(moderngekko PRIVATE PkgConfig::WAYLAND)
        endif()
        target_link_libraries(moderngekko PRIVATE
            "${MODERNGEKKO_WAYLAND_CURSOR_LIBRARY}"
            "${MODERNGEKKO_XKBCOMMON_LIBRARY}")
        target_compile_definitions(moderngekko PRIVATE HAVE_WAYLAND=1)
        target_compile_definitions(videovulkan PRIVATE HAVE_WAYLAND=1)
        if(MODERNGEKKO_FRONTEND_SDK)
            target_link_directories(moderngekko PRIVATE "${_moderngekko_sdk_lib}")
        endif()
    endif()
endif()
if(MODERNGEKKO_ENABLE_DYNAMIC_MODULES)
    target_sources(moderngekko_legacy PRIVATE vendor/dolphin_legacy/Common/DynamicLibrary.cpp)
    target_link_libraries(moderngekko_legacy PRIVATE ${CMAKE_DL_LIBS})
    target_compile_definitions(moderngekko_legacy PRIVATE MODERNGEKKO_ENABLE_DYNAMIC_MODULES=1)
    if(NOT MODERNGEKKO_ENABLE_DOLPHIN_RUNTIME)
        target_sources(moderngekko PRIVATE vendor/dolphin_legacy/Common/DynamicLibrary.cpp)
        target_link_libraries(moderngekko PRIVATE ${CMAKE_DL_LIBS})
    endif()
    target_compile_definitions(moderngekko PRIVATE MODERNGEKKO_ENABLE_DYNAMIC_MODULES=1)
endif()
target_compile_features(moderngekko PUBLIC cxx_std_23)
if(MODERNGEKKO_ENABLE_DOLPHIN_RUNTIME)
    target_include_directories(moderngekko PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/Source/Core")
else()
    target_include_directories(moderngekko PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin_legacy")
endif()

add_executable(moderngekko-module-info
    tools/module_info.cpp
)
target_link_libraries(moderngekko-module-info
    PRIVATE ModernGekko::Runtime
)

if(MODERNGEKKO_ENABLE_DOLPHIN_RUNTIME)
    if(TARGET SDL3-static)
        set(_moderngekko_sdl_target SDL3-static)
    elseif(TARGET SDL3::SDL3-shared)
        set(_moderngekko_sdl_target SDL3::SDL3-shared)
    elseif(TARGET SDL3::SDL3)
        set(_moderngekko_sdl_target SDL3::SDL3)
    else()
        message(FATAL_ERROR "No usable SDL3 target is available for the frontend")
    endif()
    add_executable(moderngekko-run
        tools/moderngekko_run.cpp
        tools/netplay_compatibility.cpp
        tools/netplay_router.cpp
        tools/netplay_session.cpp
        tools/frontend_config.cpp
        tools/dol_patch.cpp
        tools/launcher_music.cpp
        tools/third_party/stb_vorbis.c
        tools/text_paths.cpp
        vendor/dolphin/Externals/imgui/imgui/backends/imgui_impl_sdl3.cpp
        vendor/dolphin/Externals/imgui/imgui/backends/imgui_impl_sdlrenderer3.cpp)
    target_include_directories(moderngekko-run PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/Source/Core"
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/GXRuntime/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/Externals/imgui/imgui/backends")
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        target_compile_definitions(moderngekko-run PRIVATE _ARCH_64=1)
    else()
        target_compile_definitions(moderngekko-run PRIVATE _ARCH_32=1)
    endif()
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x64|x86_64|amd64|AMD64")
        target_compile_definitions(moderngekko-run PRIVATE _M_X86_64=1)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
        target_compile_definitions(moderngekko-run PRIVATE _M_ARM_64=1)
    else()
        target_compile_definitions(moderngekko-run PRIVATE _M_GENERIC=1)
    endif()
    if(MODERNGEKKO_FRONTEND_SDK AND UNIX AND NOT APPLE AND
       MODERNGEKKO_PORTABLE_DEFAULT_GAME)
        set_property(TARGET moderngekko-run PROPERTY
            BUILD_WITH_INSTALL_RPATH TRUE)
    elseif(MODERNGEKKO_FRONTEND_SDK)
        set_property(TARGET moderngekko-run PROPERTY BUILD_RPATH
            "${_moderngekko_sdk_lib}")
    endif()
    target_link_libraries(moderngekko-run PRIVATE
        ModernGekko::Runtime core uicommon imgui ${_moderngekko_sdl_target})
    if(TARGET Miniupnpc::miniupnpc)
        target_link_libraries(moderngekko-run PRIVATE Miniupnpc::miniupnpc)
        target_compile_definitions(moderngekko-run PRIVATE MODERNGEKKO_UPNP=1)
    endif()
    set_target_properties(moderngekko-run PROPERTIES
        OUTPUT_NAME "${MODERNGEKKO_RUNNER_OUTPUT_NAME}")
    # The Netplay lobby uses the launcher's UTF-8 translations.
    if(MSVC)
        target_compile_options(moderngekko-run PRIVATE /utf-8)
    endif()
    target_compile_definitions(moderngekko-run PRIVATE
        MODERNGEKKO_RUNNER_NAME="${MODERNGEKKO_RUNNER_OUTPUT_NAME}"
        MODERNGEKKO_USER_DIRECTORY_NAME="${MODERNGEKKO_USER_DIRECTORY_NAME}")
    if(MODERNGEKKO_DEFAULT_WINDOW_TITLE)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_DEFAULT_WINDOW_TITLE="${MODERNGEKKO_DEFAULT_WINDOW_TITLE}")
    endif()
    if(MODERNGEKKO_SCREENSHOT_NAME)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_SCREENSHOT_NAME="${MODERNGEKKO_SCREENSHOT_NAME}")
    endif()
    if(MODERNGEKKO_REQUIRED_DISC_ID)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_REQUIRED_DISC_ID="${MODERNGEKKO_REQUIRED_DISC_ID}")
    endif()
    if(MODERNGEKKO_GAMES)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_GAMES="${MODERNGEKKO_GAMES_DEFINITION}")
    endif()
    if(MODERNGEKKO_REQUIRED_DOL_SHA256)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_REQUIRED_DOL_SHA256="${MODERNGEKKO_REQUIRED_DOL_SHA256}")
    endif()
    if(MODERNGEKKO_REQUIRED_REL_SHA256)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_REQUIRED_REL_SHA256="${MODERNGEKKO_REQUIRED_REL_SHA256}")
    endif()
    if(MODERNGEKKO_REQUIRED_ASSETS_SHA256)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_REQUIRED_ASSETS_SHA256="${MODERNGEKKO_REQUIRED_ASSETS_SHA256}")
    endif()
    if(MODERNGEKKO_PORTABLE_DEFAULT_GAME)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_PORTABLE_DEFAULT_GAME=1)
    endif()
    if(MODERNGEKKO_GAMECUBE_CONTROLLERS)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_GAMECUBE_CONTROLLERS=1)
    endif()
    if(MODERNGEKKO_USER_DIRECTORY_IN_DOCUMENTS)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_USER_DIRECTORY_IN_DOCUMENTS=1)
    endif()
    if(MODERNGEKKO_DOL_PATCH_MANIFEST)
        get_filename_component(_moderngekko_dol_patch_name
            "${MODERNGEKKO_DOL_PATCH_MANIFEST}" NAME)
        target_compile_definitions(moderngekko-run PRIVATE
            MODERNGEKKO_DOL_PATCH_MANIFEST="patches/${_moderngekko_dol_patch_name}")
    endif()
    add_custom_command(TARGET moderngekko-run POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/Data/Sys"
                "$<TARGET_FILE_DIR:moderngekko-run>/Sys")
    if(MODERNGEKKO_DOL_PATCH_MANIFEST)
        add_custom_command(TARGET moderngekko-run POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory
                    "$<TARGET_FILE_DIR:moderngekko-run>/patches"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${MODERNGEKKO_DOL_PATCH_MANIFEST}"
                    "$<TARGET_FILE_DIR:moderngekko-run>/patches/${_moderngekko_dol_patch_name}")
    endif()
    # Each game INI (Sys/GameSettings/<disc ID>.ini) replaces the bundled one
    # of the same name, or adds it.
    foreach(_moderngekko_settings IN LISTS MODERNGEKKO_GAME_SETTINGS_OVERRIDE)
        get_filename_component(_moderngekko_settings_name
            "${_moderngekko_settings}" NAME)
        add_custom_command(TARGET moderngekko-run POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${_moderngekko_settings}"
                    "$<TARGET_FILE_DIR:moderngekko-run>/Sys/GameSettings/${_moderngekko_settings_name}")
    endforeach()
    # The Netplay lobby (run by moderngekko-run) draws Resources/lobby-art.png
    # next to itself on its left; without it the lobby is text only.
    moderngekko_add_resource(moderngekko-run "${MODERNGEKKO_LOBBY_ART}" lobby-art.png)
    # Resources/app-icon.png: the icon of the lobby's and the game's windows
    # (the launcher copies it too).
    moderngekko_add_resource(moderngekko-run "${MODERNGEKKO_APP_ICON}" app-icon.png)
    # Resources/lobby-background.png fills the lobby behind its panels; a
    # grid floor in it slides as in the launcher (tools/moving_background.hpp).
    moderngekko_add_resource(moderngekko-run "${MODERNGEKKO_LOBBY_BACKGROUND}"
                             lobby-background.png)
    # Resources/lobby-background: the same in layers, that move
    # (tools/launcher_banner.hpp); shown instead when it is there.
    moderngekko_add_resource_folder(moderngekko-run "${MODERNGEKKO_LOBBY_BACKGROUND_LAYERS}"
                                    lobby-background)
    # And plays Resources/lobby-music.ogg or .mp3 (decoded by
    # tools/third_party/stb_vorbis.c or dr_mp3.h, see moderngekko_use_music_output
    # for where the sound goes).
    moderngekko_music_name(_lobby_music_name "${MODERNGEKKO_LOBBY_MUSIC}" lobby-music)
    moderngekko_add_resource(moderngekko-run "${MODERNGEKKO_LOBBY_MUSIC}" ${_lobby_music_name})
    moderngekko_use_music_output(moderngekko-run)
    # Resources/borders: the pictures beside a 4:3 game. The runner draws the
    # one config.ini names; the launcher, next to it, lists them in Settings.
    moderngekko_add_resource_folder(moderngekko-run "${MODERNGEKKO_GAME_BORDERS}" borders)
    # Sys/Shaders/ModernGekko: the fork's picture effects (shaders/), which the
    # in-game menu's Quick settings and the launcher's Settings offer; Dolphin
    # looks for post-processing shaders in Sys/Shaders.
    add_custom_target(moderngekko_run_shaders
        COMMAND "${CMAKE_COMMAND}"
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/shaders"
                "-DDESTINATION=$<TARGET_FILE_DIR:moderngekko-run>/Sys/Shaders/ModernGekko"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CopyOptionalResourceFolder.cmake"
        COMMENT "Copying shaders/ into Sys/Shaders/ModernGekko"
        VERBATIM)
    add_dependencies(moderngekko-run moderngekko_run_shaders)

    # Folders whose names aren't plain ASCII (GitHub issue #5, a Windows user
    # folder with an accent): tools/text_paths.hpp, SDL and the runner as the
    # launcher starts it (tests/text_paths_test.cpp). Left out of a plain
    # build (EXCLUDE_FROM_ALL), so a release build can still make it on its
    # own, as the release workflow does on Windows and Linux:
    #   cmake --build <build> --target moderngekko_text_paths_test
    add_executable(moderngekko_text_paths_test EXCLUDE_FROM_ALL
        tests/text_paths_test.cpp
        tools/text_paths.cpp)
    target_include_directories(moderngekko_text_paths_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_text_paths_test PRIVATE cxx_std_23)
    target_link_libraries(moderngekko_text_paths_test PRIVATE ${_moderngekko_sdl_target})
    if(MSVC)
        target_compile_options(moderngekko_text_paths_test PRIVATE /utf-8)
    endif()
    if(BUILD_TESTING)
        set_target_properties(moderngekko_text_paths_test PROPERTIES EXCLUDE_FROM_ALL OFF)
        add_test(NAME moderngekko.text_paths
                 COMMAND moderngekko_text_paths_test --runner $<TARGET_FILE:moderngekko-run>)
    endif()

    add_executable(moderngekko-launcher
        tools/moderngekko_launcher.cpp
        tools/frontend_config.cpp
        tools/dol_patch.cpp
        tools/launcher_music.cpp
        tools/third_party/stb_vorbis.c
        tools/launcher_picture.cpp
        tools/launcher_preview_video.cpp
        tools/launcher_process.cpp
        tools/launcher_update.cpp
        tools/windows_firewall.cpp
        tools/text_paths.cpp
        vendor/dolphin/Externals/imgui/imgui/backends/imgui_impl_sdl3.cpp
        vendor/dolphin/Externals/imgui/imgui/backends/imgui_impl_sdlrenderer3.cpp)
    target_include_directories(moderngekko-launcher PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools"
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/picojson"
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/Source/Core"
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/Externals/imgui/imgui/backends")
    # The interface translations (tools/launcher_text.hpp) are written in
    # UTF-8; MSVC otherwise reads sources in the system's code page.
    if(MSVC)
        target_compile_options(moderngekko-launcher PRIVATE /utf-8)
    endif()
    # The launcher only calls the game-inspection surface directly, but the
    # Dolphin static libraries still require the Host_* callbacks implemented
    # in the runtime object. Keep that object from being discarded by the
    # static linker.
    if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.24)
        target_link_libraries(moderngekko-launcher PRIVATE
            "$<LINK_LIBRARY:WHOLE_ARCHIVE,moderngekko>"
            discio core uicommon imgui ${_moderngekko_sdl_target})
    elseif((UNIX AND NOT APPLE) OR MINGW)
        target_link_libraries(moderngekko-launcher PRIVATE
            "-Wl,--whole-archive" moderngekko "-Wl,--no-whole-archive"
            discio core uicommon imgui ${_moderngekko_sdl_target})
    else()
        target_link_libraries(moderngekko-launcher PRIVATE
            ModernGekko::Runtime discio imgui ${_moderngekko_sdl_target})
    endif()
    set_target_properties(moderngekko-launcher PROPERTIES
        OUTPUT_NAME "${MODERNGEKKO_LAUNCHER_OUTPUT_NAME}")
    target_compile_definitions(moderngekko-launcher PRIVATE
        MODERNGEKKO_FRONTEND_NAME="${MODERNGEKKO_FRONTEND_NAME}"
        MODERNGEKKO_RUNNER_FILENAME="${MODERNGEKKO_RUNNER_OUTPUT_NAME}"
        MODERNGEKKO_USER_DIRECTORY_NAME="${MODERNGEKKO_USER_DIRECTORY_NAME}"
        MODERNGEKKO_LOG_FILENAME="${MODERNGEKKO_LOG_FILENAME}"
        # The PLAY page's "Start from savestate" choice.
        MODERNGEKKO_SAVESTATES=$<BOOL:${MODERNGEKKO_SAVESTATES}>)
    if(MODERNGEKKO_REQUIRED_DISC_ID)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_REQUIRED_DISC_ID="${MODERNGEKKO_REQUIRED_DISC_ID}")
    endif()
    if(MODERNGEKKO_LAUNCHER_TITLE)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_LAUNCHER_TITLE="${MODERNGEKKO_LAUNCHER_TITLE}")
    endif()
    if(MODERNGEKKO_PUBLISHER)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_PUBLISHER="${MODERNGEKKO_PUBLISHER}")
    endif()
    if(MODERNGEKKO_PREVIOUS_USER_DIRECTORY_NAMES)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_PREVIOUS_USER_DIRECTORY_NAMES="${MODERNGEKKO_PREVIOUS_USER_DIRECTORY_NAMES_DEFINITION}")
    endif()
    if(MODERNGEKKO_GAMES)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_GAMES="${MODERNGEKKO_GAMES_DEFINITION}")
    endif()
    if(MODERNGEKKO_REQUIRED_DOL_SHA256)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_REQUIRED_DOL_SHA256="${MODERNGEKKO_REQUIRED_DOL_SHA256}")
    endif()
    if(MODERNGEKKO_REQUIRED_REL_SHA256)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_REQUIRED_REL_SHA256="${MODERNGEKKO_REQUIRED_REL_SHA256}")
    endif()
    if(MODERNGEKKO_REQUIRED_ASSETS_SHA256)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_REQUIRED_ASSETS_SHA256="${MODERNGEKKO_REQUIRED_ASSETS_SHA256}")
    endif()
    if(MODERNGEKKO_PORTABLE_DEFAULT_GAME)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_PORTABLE_DEFAULT_GAME=1)
    endif()
    if(MODERNGEKKO_GAMECUBE_CONTROLLERS)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_GAMECUBE_CONTROLLERS=1)
    endif()
    if(MODERNGEKKO_USER_DIRECTORY_IN_DOCUMENTS)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_USER_DIRECTORY_IN_DOCUMENTS=1)
    endif()
    if(MODERNGEKKO_DOL_PATCH_MANIFEST)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_DOL_PATCH_MANIFEST="patches/${_moderngekko_dol_patch_name}")
    endif()
    if(MODERNGEKKO_FRONTEND_VERSION AND MODERNGEKKO_UPDATE_REPOSITORY)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_FRONTEND_VERSION="${MODERNGEKKO_FRONTEND_VERSION}"
            MODERNGEKKO_UPDATE_REPOSITORY="${MODERNGEKKO_UPDATE_REPOSITORY}")
    endif()
    if(MODERNGEKKO_DISC_PREPARER_OUTPUT_NAME)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_DISC_PREPARER_FILENAME="${MODERNGEKKO_DISC_PREPARER_OUTPUT_NAME}")
    endif()
    if(MODERNGEKKO_FRONTEND_VERSION)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_TITLE_VERSION="${MODERNGEKKO_FRONTEND_VERSION}")
    endif()
    if(MODERNGEKKO_BUILD_ID)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_BUILD_ID="${MODERNGEKKO_BUILD_ID}")
    endif()
    if(MODERNGEKKO_ACCEPTED_SOURCE_DISC_ID)
        target_compile_definitions(moderngekko-launcher PRIVATE
            MODERNGEKKO_ACCEPTED_SOURCE_DISC_ID="${MODERNGEKKO_ACCEPTED_SOURCE_DISC_ID}")
    endif()
    # The launcher looks for Resources/launcher-banner.png next to itself and
    # shows it at the top of the Play page; without it the page is text only.
    moderngekko_add_resource(moderngekko-launcher "${MODERNGEKKO_LAUNCHER_BANNER}"
                             launcher-banner.png)
    # Resources/banner: the same banner in layers, that move
    # (tools/launcher_banner.hpp); shown instead when it is there.
    moderngekko_add_resource_folder(moderngekko-launcher "${MODERNGEKKO_LAUNCHER_BANNER_LAYERS}"
                                    banner)
    # Resources/title: the title screen and the scene behind the pages
    # (tools/launcher_title.hpp).
    moderngekko_add_resource_folder(moderngekko-launcher "${MODERNGEKKO_LAUNCHER_TITLE_SCREEN}"
                                    title)
    # Resources/controls: the Controls page's drawings, which light up the
    # buttons and keys held. Without them the page shows its list alone.
    moderngekko_add_resource_folder(moderngekko-launcher "${MODERNGEKKO_LAUNCHER_CONTROLS_ART}"
                                    controls)
    # Resources/launcher-mods.png: the picture of the Mods & expansions page's
    # EXPANSIONS panel. Without it the panel is text only.
    moderngekko_add_resource(moderngekko-launcher "${MODERNGEKKO_LAUNCHER_MODS_ART}"
                             launcher-mods.png)
    # Resources/app-icon.png: the launcher window's icon.
    moderngekko_add_resource(moderngekko-launcher "${MODERNGEKKO_APP_ICON}" app-icon.png)
    # Resources/launcher-background.png fills the window behind the pages (a
    # grid floor in it slides, see tools/moving_background.hpp), and
    # Resources/launcher-music.ogg (or .mp3) loops while the launcher is open.
    moderngekko_add_resource(moderngekko-launcher "${MODERNGEKKO_LAUNCHER_BACKGROUND}"
                             launcher-background.png)
    moderngekko_music_name(_launcher_music_name "${MODERNGEKKO_LAUNCHER_MUSIC}" launcher-music)
    moderngekko_add_resource(moderngekko-launcher "${MODERNGEKKO_LAUNCHER_MUSIC}"
                             ${_launcher_music_name})
    moderngekko_use_music_output(moderngekko-launcher)
    # Resources/patch-notes.txt fills the PLAY page's PATCH NOTES panel
    # (format in tools/launcher_patch_notes.hpp).
    moderngekko_add_resource(moderngekko-launcher "${MODERNGEKKO_LAUNCHER_PATCH_NOTES}"
                             patch-notes.txt)
    # Resources/complete-save: the save Game Files can install.
    moderngekko_add_resource_folder(moderngekko-launcher "${MODERNGEKKO_COMPLETE_SAVE}"
                                    complete-save)
    # Resources/game-select: the game selection screen's art.
    moderngekko_add_resource_folder(moderngekko-launcher "${MODERNGEKKO_GAME_SELECT}"
                                    game-select)
    # The launcher embeds the Noto Sans CJK glyphs of its Japanese texts
    # (tools/launcher_cjk_font.inc); the font's license travels with every build.
    add_custom_command(TARGET moderngekko-launcher POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
                "$<TARGET_FILE_DIR:moderngekko-launcher>/Resources/licenses"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/fonts/NotoSansCJK-OFL.txt"
                "$<TARGET_FILE_DIR:moderngekko-launcher>/Resources/licenses/NotoSansCJK-OFL.txt")
    if(MODERNGEKKO_FRONTEND_SDK AND UNIX AND NOT APPLE AND
       MODERNGEKKO_PORTABLE_DEFAULT_GAME)
        set_property(TARGET moderngekko-launcher PROPERTY
            BUILD_WITH_INSTALL_RPATH TRUE)
    elseif(MODERNGEKKO_FRONTEND_SDK)
        set_property(TARGET moderngekko-launcher PROPERTY BUILD_RPATH
            "${_moderngekko_sdk_lib}")
    endif()
    if(UNIX AND NOT APPLE)
        set_target_properties(moderngekko-run moderngekko-launcher PROPERTIES
            INSTALL_RPATH "$ORIGIN/lib")
    endif()
    add_dependencies(moderngekko-launcher moderngekko-run)

    add_executable(moderngekko-port
        tools/moderngekko_port.cpp
        tools/pgo_support.cpp)
    target_link_libraries(moderngekko-port PRIVATE ModernGekko::Runtime)
    target_include_directories(moderngekko-port PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_definitions(moderngekko-port PRIVATE
        MODERNGEKKO_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    if(DOLRECOMP_ENABLE_LLVM)
        target_compile_definitions(moderngekko-port PRIVATE
            MODERNGEKKO_DOLRECOMP_LLVM=1)
    endif()
    add_dependencies(moderngekko-port dolrecomp moderngekko-run)
    # A custom target rather than POST_BUILD on moderngekko-port. POST_BUILD only
    # fires when its own target relinks, so bumping DolRecomp rebuilt the
    # recompiler while leaving the stale copy in place -- and moderngekko-port
    # runs the copy beside itself, so it silently kept recompiling with the old
    # binary and reported success. It cannot hang off dolrecomp either:
    # add_custom_command(TARGET) requires the target be defined in the same
    # directory, and dolrecomp comes from add_subdirectory. A custom target is
    # always considered out of date, and copy_if_different makes that cheap.
    add_custom_target(moderngekko-port-recompiler ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:dolrecomp>"
                "$<TARGET_FILE_DIR:moderngekko-port>"
        DEPENDS dolrecomp
        COMMENT "Refreshing dolrecomp beside moderngekko-port")
    add_dependencies(moderngekko-port moderngekko-port-recompiler)
endif()

if(WIN32)
    set_target_properties(moderngekko PROPERTIES
        OUTPUT_NAME moderngekko_runtime)
    target_compile_definitions(moderngekko_legacy PRIVATE
        WIN32_LEAN_AND_MEAN NOMINMAX)
    target_compile_definitions(moderngekko_dolphin_video PRIVATE
        WIN32_LEAN_AND_MEAN NOMINMAX)
    foreach(_moderngekko_windows_target
            moderngekko
            moderngekko-module-info
            moderngekko-run
            moderngekko-launcher
            moderngekko-port)
        if(TARGET ${_moderngekko_windows_target})
            target_compile_definitions(${_moderngekko_windows_target} PRIVATE
                WIN32_LEAN_AND_MEAN NOMINMAX)
            if(MSVC)
                target_compile_options(${_moderngekko_windows_target} PRIVATE
                    /Zc:preprocessor)
            endif()
        endif()
    endforeach()
    # The launcher and the runner are windowed programs: opened from the
    # desktop, or the runner from the launcher, no console window comes with
    # them. main() stays their entry point, and the runner's output still goes
    # where it is sent (the launcher writes it to Logs/).
    foreach(_moderngekko_window_program moderngekko-launcher moderngekko-run)
        if(TARGET ${_moderngekko_window_program})
            set_target_properties(${_moderngekko_window_program} PROPERTIES
                WIN32_EXECUTABLE ON)
            if(MSVC)
                target_link_options(${_moderngekko_window_program} PRIVATE
                    /ENTRY:mainCRTStartup)
            endif()
        endif()
    endforeach()
    # Each program's resources: the program's icon, as icon 101 (Explorer and
    # the taskbar show it, and the game's window takes it,
    # src/platform/PlatformWin32.cpp, IDI_ICON1), and its details, under
    # Properties > Details: the product's name and version, what the program
    # is (also its name in the Task Manager), who made it and its file name.
    enable_language(RC)
    set(_moderngekko_icon_resource "")
    if(MODERNGEKKO_APP_ICON_ICO)
        file(TO_NATIVE_PATH "${MODERNGEKKO_APP_ICON_ICO}" _moderngekko_icon_path)
        string(REPLACE "\\" "\\\\" _moderngekko_icon_path "${_moderngekko_icon_path}")
        set(_moderngekko_icon_resource "101 ICON \"${_moderngekko_icon_path}\"\n")
    endif()
    # The version as four numbers: 0.2.0 is 0,2,0,0.
    string(REGEX MATCHALL "[0-9]+" _moderngekko_version_numbers "${MODERNGEKKO_FRONTEND_VERSION}")
    list(APPEND _moderngekko_version_numbers 0 0 0 0)
    list(SUBLIST _moderngekko_version_numbers 0 4 _moderngekko_version_numbers)
    string(REPLACE ";" "," _moderngekko_version_numbers "${_moderngekko_version_numbers}")
    set(_moderngekko_version_text "${MODERNGEKKO_FRONTEND_VERSION}")
    if(NOT _moderngekko_version_text)
        set(_moderngekko_version_text "0")
    endif()
    set(_moderngekko_launcher_description "${MODERNGEKKO_LAUNCHER_TITLE}")
    if(NOT _moderngekko_launcher_description)
        set(_moderngekko_launcher_description "${MODERNGEKKO_FRONTEND_NAME}")
    endif()
    set(_moderngekko_runner_description "${MODERNGEKKO_DEFAULT_WINDOW_TITLE}")
    if(NOT _moderngekko_runner_description)
        set(_moderngekko_runner_description "${MODERNGEKKO_FRONTEND_NAME}")
    endif()
    set(_moderngekko_copyright "GNU GPL v3")
    if(MODERNGEKKO_PUBLISHER)
        set(_moderngekko_copyright "Copyright (C) ${MODERNGEKKO_PUBLISHER}. GNU GPL v3")
    endif()
    foreach(_moderngekko_window_program moderngekko-launcher moderngekko-run)
        if(NOT TARGET ${_moderngekko_window_program})
            continue()
        endif()
        if(_moderngekko_window_program STREQUAL "moderngekko-launcher")
            set(_moderngekko_program_file "${MODERNGEKKO_LAUNCHER_OUTPUT_NAME}")
            set(_moderngekko_program_description "${_moderngekko_launcher_description}")
        else()
            set(_moderngekko_program_file "${MODERNGEKKO_RUNNER_OUTPUT_NAME}")
            set(_moderngekko_program_description "${_moderngekko_runner_description}")
        endif()
        set(_moderngekko_program_rc
            "${CMAKE_CURRENT_BINARY_DIR}/${_moderngekko_window_program}_resources.rc")
        file(WRITE "${_moderngekko_program_rc}" "#pragma code_page(65001)
${_moderngekko_icon_resource}1 VERSIONINFO
FILEVERSION ${_moderngekko_version_numbers}
PRODUCTVERSION ${_moderngekko_version_numbers}
FILEFLAGSMASK 0x3fL
FILEFLAGS 0x0L
FILEOS 0x40004L
FILETYPE 0x1L
FILESUBTYPE 0x0L
BEGIN
    BLOCK \"StringFileInfo\"
    BEGIN
        BLOCK \"040904b0\"
        BEGIN
            VALUE \"CompanyName\", \"${MODERNGEKKO_PUBLISHER}\"
            VALUE \"FileDescription\", \"${_moderngekko_program_description}\"
            VALUE \"FileVersion\", \"${_moderngekko_version_text}\"
            VALUE \"InternalName\", \"${_moderngekko_program_file}\"
            VALUE \"LegalCopyright\", \"${_moderngekko_copyright}\"
            VALUE \"OriginalFilename\", \"${_moderngekko_program_file}.exe\"
            VALUE \"ProductName\", \"${MODERNGEKKO_FRONTEND_NAME}\"
            VALUE \"ProductVersion\", \"${_moderngekko_version_text}\"
        END
    END
    BLOCK \"VarFileInfo\"
    BEGIN
        VALUE \"Translation\", 0x409, 1200
    END
END
")
        target_sources(${_moderngekko_window_program} PRIVATE "${_moderngekko_program_rc}")
    endforeach()
endif()

if(BUILD_TESTING)
    add_executable(moderngekko_dol_patch_test
        tests/dol_patch_test.cpp
        tools/dol_patch.cpp)
    target_include_directories(moderngekko_dol_patch_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_dol_patch_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.dol_patch COMMAND moderngekko_dol_patch_test)

    add_executable(moderngekko_frontend_config_test
        tests/frontend_config_test.cpp
        tools/frontend_config.cpp)
    target_include_directories(moderngekko_frontend_config_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_frontend_config_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.frontend_config COMMAND moderngekko_frontend_config_test)

    add_executable(moderngekko_file_mods_test
        tests/file_mods_test.cpp)
    target_include_directories(moderngekko_file_mods_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_file_mods_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.file_mods COMMAND moderngekko_file_mods_test)

    add_executable(moderngekko_texture_mods_test
        tests/texture_mods_test.cpp)
    target_include_directories(moderngekko_texture_mods_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime")
    target_compile_features(moderngekko_texture_mods_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.texture_mods COMMAND moderngekko_texture_mods_test)

    add_executable(moderngekko_data_patches_test
        tests/data_patches_test.cpp)
    target_include_directories(moderngekko_data_patches_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime")
    target_compile_features(moderngekko_data_patches_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.data_patches COMMAND moderngekko_data_patches_test)

    add_executable(moderngekko_cvm_mods_test
        tests/cvm_mods_test.cpp)
    target_include_directories(moderngekko_cvm_mods_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime")
    target_compile_features(moderngekko_cvm_mods_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.cvm_mods COMMAND moderngekko_cvm_mods_test)

    add_executable(moderngekko_memory_watch_test
        tests/memory_watch_test.cpp)
    target_include_directories(moderngekko_memory_watch_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime")
    target_compile_features(moderngekko_memory_watch_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.memory_watch COMMAND moderngekko_memory_watch_test)

    add_executable(moderngekko_mod_sounds_test
        tests/mod_sounds_test.cpp)
    target_include_directories(moderngekko_mod_sounds_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime")
    target_compile_features(moderngekko_mod_sounds_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.mod_sounds COMMAND moderngekko_mod_sounds_test)

    add_executable(moderngekko_mod_hud_test
        tests/mod_hud_test.cpp)
    target_include_directories(moderngekko_mod_hud_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime")
    target_compile_features(moderngekko_mod_hud_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.mod_hud COMMAND moderngekko_mod_hud_test)

    add_executable(moderngekko_launcher_games_test
        tests/launcher_games_test.cpp)
    target_include_directories(moderngekko_launcher_games_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_games_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_games COMMAND moderngekko_launcher_games_test)

    add_executable(moderngekko_launcher_game_select_test
        tests/launcher_game_select_test.cpp)
    target_include_directories(moderngekko_launcher_game_select_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_game_select_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_game_select
             COMMAND moderngekko_launcher_game_select_test)

    add_executable(moderngekko_launcher_user_folder_test
        tests/launcher_user_folder_test.cpp)
    target_include_directories(moderngekko_launcher_user_folder_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_user_folder_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_user_folder
             COMMAND moderngekko_launcher_user_folder_test)

    add_executable(moderngekko_launcher_line_break_test
        tests/launcher_line_break_test.cpp)
    target_include_directories(moderngekko_launcher_line_break_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_line_break_test PRIVATE cxx_std_23)
    if(MSVC)
        target_compile_options(moderngekko_launcher_line_break_test PRIVATE /utf-8)
    endif()
    add_test(NAME moderngekko.launcher_line_break
             COMMAND moderngekko_launcher_line_break_test)

    add_executable(moderngekko_launcher_banner_test
        tests/launcher_banner_test.cpp)
    target_include_directories(moderngekko_launcher_banner_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_banner_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_banner
             COMMAND moderngekko_launcher_banner_test)

    add_executable(moderngekko_launcher_title_test
        tests/launcher_title_test.cpp)
    target_include_directories(moderngekko_launcher_title_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_title_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_title
             COMMAND moderngekko_launcher_title_test)

    # Header-only: the Controls page's button changes in the profile.
    add_executable(moderngekko_launcher_controls_test
        tests/launcher_controls_test.cpp)
    target_include_directories(moderngekko_launcher_controls_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_controls_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_controls
             COMMAND moderngekko_launcher_controls_test)

    add_executable(moderngekko_launcher_transition_test
        tests/launcher_transition_test.cpp)
    target_include_directories(moderngekko_launcher_transition_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_transition_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_transition
             COMMAND moderngekko_launcher_transition_test)

    # Header-only: what the runner tells the launcher while a game loads.
    add_executable(moderngekko_launcher_handoff_test
        tests/launcher_handoff_test.cpp)
    target_include_directories(moderngekko_launcher_handoff_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_handoff_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_handoff
             COMMAND moderngekko_launcher_handoff_test)

    add_executable(moderngekko_launcher_sound_test
        tests/launcher_sound_test.cpp)
    target_include_directories(moderngekko_launcher_sound_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_sound_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_sound COMMAND moderngekko_launcher_sound_test)

    add_executable(moderngekko_lobby_avatars_test
        tests/lobby_avatars_test.cpp)
    target_include_directories(moderngekko_lobby_avatars_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_lobby_avatars_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.lobby_avatars COMMAND moderngekko_lobby_avatars_test)

    # Header-only: a Netplay room's spectators, turns and rules.
    add_executable(moderngekko_lobby_room_test
        tests/lobby_room_test.cpp)
    target_include_directories(moderngekko_lobby_room_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_lobby_room_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.lobby_room COMMAND moderngekko_lobby_room_test)

    find_package(Threads REQUIRED)
    add_executable(moderngekko_launcher_preview_video_test
        tests/launcher_preview_video_test.cpp
        tools/launcher_preview_video.cpp)
    target_include_directories(moderngekko_launcher_preview_video_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_preview_video_test PRIVATE cxx_std_23)
    target_link_libraries(moderngekko_launcher_preview_video_test PRIVATE Threads::Threads)
    add_test(NAME moderngekko.launcher_preview_video
             COMMAND moderngekko_launcher_preview_video_test)

    # Header-only, so the test needs no companion translation unit.
    add_executable(moderngekko_launcher_savestates_test
        tests/launcher_savestates_test.cpp)
    target_include_directories(moderngekko_launcher_savestates_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools"
        # For Core/SavestateLayout.h, which owns the listing rules. It depends on
        # nothing but the standard library, so this pulls in no Dolphin linkage.
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/Source/Core")
    target_compile_features(moderngekko_launcher_savestates_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_savestates
             COMMAND moderngekko_launcher_savestates_test)

    # Header-only as well: the PLAY page summary (time played, mods).
    add_executable(moderngekko_launcher_summary_test
        tests/launcher_summary_test.cpp)
    target_include_directories(moderngekko_launcher_summary_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_summary_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_summary
             COMMAND moderngekko_launcher_summary_test)

    # Every interface text in the sources has a translation, and every
    # translation is still used, with the same placeholders.
    add_executable(moderngekko_launcher_text_test
        tests/launcher_text_test.cpp)
    target_include_directories(moderngekko_launcher_text_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_text_test PRIVATE cxx_std_23)
    target_compile_definitions(moderngekko_launcher_text_test PRIVATE
        MODERNGEKKO_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    if(MSVC)
        target_compile_options(moderngekko_launcher_text_test PRIVATE /utf-8)
    endif()
    add_test(NAME moderngekko.launcher_text
             COMMAND moderngekko_launcher_text_test)

    # Header-only: how the Netplay lobby labels and hides addresses, and how
    # Join Netplay splits a pasted "ip:port".
    add_executable(moderngekko_netplay_address_test
        tests/netplay_address_test.cpp)
    target_include_directories(moderngekko_netplay_address_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_netplay_address_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.netplay_address
             COMMAND moderngekko_netplay_address_test)

    # Header-only: finding the floor of a background picture that slides.
    add_executable(moderngekko_moving_background_test
        tests/moving_background_test.cpp)
    target_include_directories(moderngekko_moving_background_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_moving_background_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.moving_background
             COMMAND moderngekko_moving_background_test)

    # Header-only: the launcher's version rules and reading GitHub's answer
    # about the latest release.
    add_executable(moderngekko_launcher_update_test
        tests/launcher_update_test.cpp)
    target_include_directories(moderngekko_launcher_update_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools"
        "${CMAKE_CURRENT_SOURCE_DIR}/vendor/picojson")
    target_compile_features(moderngekko_launcher_update_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_update
             COMMAND moderngekko_launcher_update_test)

    # Header-only: the light format of the PATCH NOTES panel.
    # Header-only: the Screenshots page's listing, names and picture sizes.
    add_executable(moderngekko_launcher_screenshots_test
        tests/launcher_screenshots_test.cpp)
    target_include_directories(moderngekko_launcher_screenshots_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_screenshots_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_screenshots
             COMMAND moderngekko_launcher_screenshots_test)

    # Header-only: installing a complete save and bringing the player's back.
    add_executable(moderngekko_launcher_save_test
        tests/launcher_save_test.cpp)
    target_include_directories(moderngekko_launcher_save_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_save_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_save
             COMMAND moderngekko_launcher_save_test)

    add_executable(moderngekko_launcher_patch_notes_test
        tests/launcher_patch_notes_test.cpp)
    target_include_directories(moderngekko_launcher_patch_notes_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_launcher_patch_notes_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.launcher_patch_notes
             COMMAND moderngekko_launcher_patch_notes_test)

    # Header-only: borders.txt, choosing a 4:3 border and placing it in a bar.
    add_executable(moderngekko_game_borders_test
        tests/game_borders_test.cpp)
    target_include_directories(moderngekko_game_borders_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_game_borders_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.game_borders
             COMMAND moderngekko_game_borders_test)

    # Header-only: the in-game menu's pages and how its buttons move.
    add_executable(moderngekko_game_menu_state_test
        tests/game_menu_state_test.cpp)
    target_include_directories(moderngekko_game_menu_state_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_features(moderngekko_game_menu_state_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.game_menu_state
             COMMAND moderngekko_game_menu_state_test)

    # Header-only: the in-game menu's Controls page reading the profile.
    add_executable(moderngekko_game_menu_controls_test
        tests/game_menu_controls_test.cpp)
    target_include_directories(moderngekko_game_menu_controls_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_game_menu_controls_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.game_menu_controls
             COMMAND moderngekko_game_menu_controls_test)

    # Header-only: a screenshot's resolution, its frames and its PNG.
    add_executable(moderngekko_screenshot_steps_test
        tests/screenshot_steps_test.cpp)
    target_include_directories(moderngekko_screenshot_steps_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_screenshot_steps_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.screenshot_steps
             COMMAND moderngekko_screenshot_steps_test)

    # Header-only: the game window's size and place when it opens.
    add_executable(moderngekko_window_size_test
        tests/window_size_test.cpp)
    target_include_directories(moderngekko_window_size_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_features(moderngekko_window_size_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.window_size
             COMMAND moderngekko_window_size_test)

    # The Netplay lobby's cached hash of the game files.
    add_executable(moderngekko_game_files_hash_test
        tests/game_files_hash_test.cpp
        src/runtime/game.cpp)
    target_include_directories(moderngekko_game_files_hash_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_game_files_hash_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.game_files_hash
             COMMAND moderngekko_game_files_hash_test)

    add_executable(moderngekko_pgo_support_test
        tests/pgo_support_test.cpp
        tools/pgo_support.cpp)
    target_include_directories(moderngekko_pgo_support_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools"
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_compile_features(moderngekko_pgo_support_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.pgo_support COMMAND moderngekko_pgo_support_test)

    add_executable(moderngekko_port_command_line_test
        tests/port_command_line_test.cpp
        tools/pgo_support.cpp)
    target_include_directories(moderngekko_port_command_line_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_port_command_line_test PRIVATE cxx_std_23)
    add_test(NAME moderngekko.port_command_line
             COMMAND moderngekko_port_command_line_test)

    add_executable(moderngekko_frontend_config_gamecube_test
        tests/frontend_config_test.cpp
        tools/frontend_config.cpp)
    target_include_directories(moderngekko_frontend_config_gamecube_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools")
    target_compile_features(moderngekko_frontend_config_gamecube_test PRIVATE cxx_std_23)
    target_compile_definitions(moderngekko_frontend_config_gamecube_test PRIVATE
        MODERNGEKKO_GAMECUBE_CONTROLLERS=1)
    add_test(NAME moderngekko.frontend_config_gamecube
             COMMAND moderngekko_frontend_config_gamecube_test)

    if(MODERNGEKKO_ENABLE_DOLPHIN_RUNTIME)
        add_executable(moderngekko_automation_protocol_test
            tests/automation_protocol_test.cpp
            tools/automation_protocol.cpp)
        target_include_directories(moderngekko_automation_protocol_test PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/tools"
            "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/Source/Core")
        target_compile_features(moderngekko_automation_protocol_test PRIVATE cxx_std_23)
        add_test(NAME moderngekko.automation_protocol
                 COMMAND moderngekko_automation_protocol_test)

        add_executable(moderngekko_netplay_protocol_test
            tests/netplay_protocol_test.cpp
            tools/netplay_compatibility.cpp)
        target_include_directories(moderngekko_netplay_protocol_test PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/tools"
            "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/Source/Core"
            "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/GXRuntime/include")
        target_compile_definitions(moderngekko_netplay_protocol_test PRIVATE
            MODERNGEKKO_NETPLAY_TEST_MOD_PATH="$<TARGET_FILE:moderngekko_test_mod>")
        if(CMAKE_SIZEOF_VOID_P EQUAL 8)
            target_compile_definitions(moderngekko_netplay_protocol_test PRIVATE _ARCH_64=1)
        else()
            target_compile_definitions(moderngekko_netplay_protocol_test PRIVATE _ARCH_32=1)
        endif()
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "x64|x86_64|amd64|AMD64")
            target_compile_definitions(moderngekko_netplay_protocol_test PRIVATE _M_X86_64=1)
        elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
            target_compile_definitions(moderngekko_netplay_protocol_test PRIVATE _M_ARM_64=1)
        else()
            target_compile_definitions(moderngekko_netplay_protocol_test PRIVATE _M_GENERIC=1)
        endif()
        if(MINGW)
            target_link_libraries(moderngekko_netplay_protocol_test PRIVATE
                "-Wl,--whole-archive" moderngekko "-Wl,--no-whole-archive" core uicommon)
        elseif(CMAKE_VERSION VERSION_GREATER_EQUAL 3.24)
            target_link_libraries(moderngekko_netplay_protocol_test PRIVATE
                "$<LINK_LIBRARY:WHOLE_ARCHIVE,moderngekko>" core uicommon)
        elseif(UNIX AND NOT APPLE)
            target_link_libraries(moderngekko_netplay_protocol_test PRIVATE
                "-Wl,--whole-archive" moderngekko "-Wl,--no-whole-archive" core uicommon)
        else()
            target_link_libraries(moderngekko_netplay_protocol_test PRIVATE
                ModernGekko::Runtime core uicommon)
        endif()
        if(WIN32)
            # The same treatment the non-test Windows targets get from the loop
            # above, which runs before the test targets exist and so misses
            # them. WIN32_LEAN_AND_MEAN keeps windows.h from pulling in
            # winsock.h, which would clash with the winsock2.h this reaches
            # through Dolphin's networking headers ('sockaddr' redefinition).
            target_compile_definitions(moderngekko_netplay_protocol_test PRIVATE
                WIN32_LEAN_AND_MEAN NOMINMAX)
            if(MSVC)
                # Dolphin's headers use __VA_OPT__, which the traditional
                # preprocessor cannot parse.
                target_compile_options(moderngekko_netplay_protocol_test PRIVATE
                    /Zc:preprocessor)
            endif()
        endif()
        add_test(NAME moderngekko.netplay_protocol COMMAND moderngekko_netplay_protocol_test)
    endif()

    add_executable(moderngekko_game_inspect_test tests/game_inspect_test.cpp)
    target_link_libraries(moderngekko_game_inspect_test PRIVATE ModernGekko::LegacyRuntime)
    add_test(NAME moderngekko.game_inspect COMMAND moderngekko_game_inspect_test)

    add_executable(moderngekko_module_abi_test
        tests/module_abi_test.c
    )
    target_link_libraries(moderngekko_module_abi_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.module_abi
             COMMAND moderngekko_module_abi_test)

    # Checks the vendored GXRuntime CPUState against the ABI version ModernGekko
    # publishes. The two headers share the DOLRECOMP_CPU_H guard, so drift between
    # them is invisible to every other target; this one compiles the GXRuntime
    # header on its own so a mismatch fails the build instead of surfacing as a
    # "CPU ABI mismatch" module rejection at run time.
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/GXRuntime/include/core/cpu.h")
        add_executable(moderngekko_cpu_abi_conformance_test
            tests/cpu_abi_conformance_test.c
        )
        target_include_directories(moderngekko_cpu_abi_conformance_test PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin/GXRuntime/include")
        # _Static_assert needs C11. MSVC defaults to an older mode and rejects it
        # outright, so ask for the standard rather than relying on the default.
        set_target_properties(moderngekko_cpu_abi_conformance_test PROPERTIES
            C_STANDARD 11
            C_STANDARD_REQUIRED ON)
        add_test(NAME moderngekko.cpu_abi_conformance
                 COMMAND moderngekko_cpu_abi_conformance_test)
    else()
        message(STATUS
            "vendor/dolphin is not checked out; skipping the CPU ABI conformance test")
    endif()

    add_library(moderngekko_test_module SHARED
        tests/fixtures/test_module.c
    )
    target_link_libraries(moderngekko_test_module
        PRIVATE ModernGekko::ABI
    )
    set_target_properties(moderngekko_test_module PROPERTIES
        PREFIX ""
        OUTPUT_NAME "moderngekko_test_module"
    )
    add_library(moderngekko_missing_export_module SHARED
        tests/fixtures/missing_export.c)
    set_target_properties(moderngekko_missing_export_module PROPERTIES
        PREFIX "" OUTPUT_NAME "moderngekko_missing_export_module")

    add_executable(moderngekko_module_loader_test
        tests/module_loader_test.cpp
    )
    target_link_libraries(moderngekko_module_loader_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    target_compile_definitions(moderngekko_module_loader_test
        PRIVATE
            MODERNGEKKO_TEST_MODULE_PATH="$<TARGET_FILE:moderngekko_test_module>"
            MODERNGEKKO_MISSING_EXPORT_MODULE_PATH="$<TARGET_FILE:moderngekko_missing_export_module>"
    )
    add_dependencies(moderngekko_module_loader_test moderngekko_test_module
                     moderngekko_missing_export_module)
    add_test(NAME moderngekko.module_loader
             COMMAND moderngekko_module_loader_test)

    add_library(moderngekko_test_mod SHARED
        tests/fixtures/test_mod.c
    )
    target_link_libraries(moderngekko_test_mod
        PRIVATE ModernGekko::ABI
    )
    set_target_properties(moderngekko_test_mod PROPERTIES
        PREFIX ""
        OUTPUT_NAME "fixture.mgm"
    )
    add_executable(moderngekko_mod_loader_test
        tests/mod_loader_test.cpp
    )
    target_link_libraries(moderngekko_mod_loader_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    target_compile_definitions(moderngekko_mod_loader_test
        PRIVATE
            MODERNGEKKO_TEST_MOD_DIR="$<TARGET_FILE_DIR:moderngekko_test_mod>"
    )
    add_dependencies(moderngekko_mod_loader_test moderngekko_test_mod)
    if(TARGET moderngekko_netplay_protocol_test)
        add_dependencies(moderngekko_netplay_protocol_test moderngekko_test_mod)
    endif()
    add_test(NAME moderngekko.mod_loader
             COMMAND moderngekko_mod_loader_test)

    add_executable(moderngekko_cpu_primitives_test
        tests/cpu_primitives_test.cpp
    )
    target_link_libraries(moderngekko_cpu_primitives_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    target_include_directories(moderngekko_cpu_primitives_test
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin_legacy"
    )
    add_test(NAME moderngekko.cpu_primitives
             COMMAND moderngekko_cpu_primitives_test)

    if(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # Header-only, and built wherever the rule it covers has an
        # implementation. On other platforms the test is a no-op main, so there
        # is nothing to run.
        add_executable(moderngekko_cache_affinity_test
            tests/cache_affinity_test.cpp)
        target_include_directories(moderngekko_cache_affinity_test PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/tools")
        target_compile_features(moderngekko_cache_affinity_test PRIVATE cxx_std_23)
        add_test(NAME moderngekko.cache_affinity
                 COMMAND moderngekko_cache_affinity_test)
    endif()

    add_executable(moderngekko_address_space_test
        tests/address_space_test.cpp
    )
    target_link_libraries(moderngekko_address_space_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.address_space
             COMMAND moderngekko_address_space_test)

    add_library(moderngekko_runtime_test_module SHARED
        tests/fixtures/runtime_test_module.c
    )
    target_link_libraries(moderngekko_runtime_test_module
        PRIVATE ModernGekko::ABI
    )
    set_target_properties(moderngekko_runtime_test_module PROPERTIES
        PREFIX ""
        OUTPUT_NAME "moderngekko_runtime_test_module"
    )

    add_executable(moderngekko_runtime_test
        tests/runtime_test.cpp
    )
    target_link_libraries(moderngekko_runtime_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    target_compile_definitions(moderngekko_runtime_test
        PRIVATE
            MODERNGEKKO_RUNTIME_TEST_MODULE_PATH="$<TARGET_FILE:moderngekko_runtime_test_module>"
    )
    add_dependencies(moderngekko_runtime_test moderngekko_runtime_test_module)
    add_test(NAME moderngekko.runtime
             COMMAND moderngekko_runtime_test)

    add_executable(moderngekko_dol_loader_test
        tests/dol_loader_test.cpp
    )
    target_link_libraries(moderngekko_dol_loader_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.dol_loader
             COMMAND moderngekko_dol_loader_test)

    add_executable(moderngekko_boot_environment_test
        tests/boot_environment_test.cpp
    )
    target_link_libraries(moderngekko_boot_environment_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.boot_environment
             COMMAND moderngekko_boot_environment_test)

    add_executable(moderngekko_gekko_definitions_test
        tests/gekko_definitions_test.cpp
    )
    target_link_libraries(moderngekko_gekko_definitions_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    target_include_directories(moderngekko_gekko_definitions_test
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/vendor/dolphin_legacy"
    )
    add_test(NAME moderngekko.gekko_definitions
             COMMAND moderngekko_gekko_definitions_test)

    add_executable(moderngekko_interpreter_test
        tests/interpreter_test.cpp
    )
    target_link_libraries(moderngekko_interpreter_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.interpreter
             COMMAND moderngekko_interpreter_test)

    add_executable(moderngekko_hardware_core_test
        tests/hardware_core_test.cpp
    )
    target_link_libraries(moderngekko_hardware_core_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.hardware_core
             COMMAND moderngekko_hardware_core_test)

    add_executable(moderngekko_io_services_test
        tests/io_services_test.cpp
    )
    target_link_libraries(moderngekko_io_services_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.io_services
             COMMAND moderngekko_io_services_test)

    add_executable(moderngekko_audio_system_test
        tests/audio_system_test.cpp
    )
    target_link_libraries(moderngekko_audio_system_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.audio_system
             COMMAND moderngekko_audio_system_test)

    add_executable(moderngekko_gx_commands_test
        tests/gx_commands_test.cpp
    )
    target_link_libraries(moderngekko_gx_commands_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.gx_commands
             COMMAND moderngekko_gx_commands_test)

    add_executable(moderngekko_gx_state_test
        tests/gx_state_test.cpp
    )
    target_link_libraries(moderngekko_gx_state_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.gx_state
             COMMAND moderngekko_gx_state_test)

    add_executable(moderngekko_gx_vertex_test
        tests/gx_vertex_test.cpp
    )
    target_link_libraries(moderngekko_gx_vertex_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.gx_vertex
             COMMAND moderngekko_gx_vertex_test)

    add_executable(moderngekko_gx_conformance_test
        tests/gx_conformance_test.cpp
    )
    target_link_libraries(moderngekko_gx_conformance_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.gx_conformance
             COMMAND moderngekko_gx_conformance_test)

    add_executable(moderngekko_gx_texture_test
        tests/gx_texture_test.cpp
    )
    target_link_libraries(moderngekko_gx_texture_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.gx_texture
             COMMAND moderngekko_gx_texture_test)

    add_executable(moderngekko_gx_pipeline_test
        tests/gx_pipeline_test.cpp
    )
    target_link_libraries(moderngekko_gx_pipeline_test
        PRIVATE ModernGekko::LegacyRuntime
    )
    add_test(NAME moderngekko.gx_pipeline
             COMMAND moderngekko_gx_pipeline_test)

    add_executable(moderngekko_dolphin_shader_test
        tests/dolphin_shader_test.cpp
    )
    target_link_libraries(moderngekko_dolphin_shader_test
        PRIVATE ModernGekko::DolphinVideo
    )
    add_test(NAME moderngekko.dolphin_shader
             COMMAND moderngekko_dolphin_shader_test)
endif()
