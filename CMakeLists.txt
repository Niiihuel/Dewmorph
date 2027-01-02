cmake_minimum_required(VERSION 3.22)
project(Dewmorph VERSION 0.0.1 LANGUAGES C CXX)

# Morphglass from a checkout beside this one.
# shortcut: only a local checkout; fetch it from GitHub by the commit of packaging/arch/PKGBUILD for who has none.
set(DEWMORPH_MORPHGLASS "${CMAKE_CURRENT_SOURCE_DIR}/../Morphglass" CACHE PATH "Checkout of Morphglass")
set(MORPHGLASS_BUILD_SDL ON)
# Over what a build from before has kept.
set(MORPHGLASS_BUILD_FFMPEG ON CACHE BOOL "" FORCE)
set(MORPHGLASS_BUILD_TESTS OFF)
set(MORPHGLASS_SYMBOL_SCAN_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/Source")
add_subdirectory("${DEWMORPH_MORPHGLASS}" "${CMAKE_CURRENT_BINARY_DIR}/_deps/morphglass-build" EXCLUDE_FROM_ALL)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
# The kit's symbols and those of Symbols/, which it has none of, in the one archive that it reads.
file(GLOB symbols CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Symbols/*.json")
file(GLOB kitSymbols CONFIGURE_DEPENDS "${MORPHGLASS_SYSTEM_SYMBOLS_DIR}/*.json")
set(symbolsManifest "${DEWMORPH_MORPHGLASS}/Resources/System.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${symbols} ${kitSymbols} "${symbolsManifest}")
file(READ "${symbolsManifest}" manifest)
foreach(symbol IN LISTS symbols)
    get_filename_component(name "${symbol}" NAME_WLE)
    string(JSON count LENGTH "${manifest}" symbols)
    string(JSON manifest SET "${manifest}" symbols ${count} "\"${name}\"")
endforeach()
set(resources "${CMAKE_CURRENT_BINARY_DIR}/Resources")
file(COPY ${kitSymbols} ${symbols} DESTINATION "${resources}/Symbols")
file(CONFIGURE OUTPUT "${resources}/System.json" CONTENT "${manifest}" @ONLY)
set(compiler "${DEWMORPH_MORPHGLASS}/script/resources/build_resources.py")
add_custom_command(OUTPUT "${resources}/Morphglass.resources"
    COMMAND "${Python3_EXECUTABLE}" "${compiler}" "${resources}/System.json" --symbols "${resources}/Symbols"
        --output "${resources}/Morphglass.resources"
    DEPENDS "${resources}/System.json" ${symbols} ${kitSymbols} "${compiler}"
    VERBATIM)
set_target_properties(MorphglassSystemResources PROPERTIES MORPHGLASS_ARCHIVE "${resources}/Morphglass.resources")

find_package(SDL3 3.4 REQUIRED CONFIG)
find_package(PkgConfig REQUIRED)
find_package(CURL 7.85 REQUIRED)
pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
pkg_check_modules(ARCHIVE REQUIRED IMPORTED_TARGET libarchive)
pkg_check_modules(GBM REQUIRED IMPORTED_TARGET gbm libdrm)
pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0 gio-unix-2.0)
pkg_check_modules(PAM REQUIRED IMPORTED_TARGET pam)
pkg_check_modules(PIPEWIRE REQUIRED IMPORTED_TARGET libpipewire-0.3)
pkg_check_modules(PNG REQUIRED IMPORTED_TARGET libpng)
pkg_check_modules(POLKIT REQUIRED IMPORTED_TARGET polkit-agent-1)
pkg_check_modules(RSVG REQUIRED IMPORTED_TARGET librsvg-2.0)
pkg_check_modules(WIREPLUMBER REQUIRED IMPORTED_TARGET wireplumber-0.5)
pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
pkg_get_variable(waylandProtocols wayland-protocols pkgdatadir)

# The layer shell names a type of the other.
set(layerShell "${CMAKE_CURRENT_SOURCE_DIR}/Protocols/wlr-layer-shell-unstable-v1.xml")
set(screenCopy "${CMAKE_CURRENT_SOURCE_DIR}/Protocols/wlr-screencopy-unstable-v1.xml")
set(backdrop "${CMAKE_CURRENT_SOURCE_DIR}/Protocols/dewmorph-backdrop-v1.xml")
set(gammaControl "${CMAKE_CURRENT_SOURCE_DIR}/Protocols/wlr-gamma-control-unstable-v1.xml")
set(xdgShell "${waylandProtocols}/stable/xdg-shell/xdg-shell.xml")
set(cardBuffers "${waylandProtocols}/stable/linux-dmabuf/linux-dmabuf-v1.xml")
set(copyCapture "${waylandProtocols}/staging/ext-image-copy-capture/ext-image-copy-capture-v1.xml")
set(captureSource "${waylandProtocols}/staging/ext-image-capture-source/ext-image-capture-source-v1.xml")
set(toplevelList "${waylandProtocols}/staging/ext-foreign-toplevel-list/ext-foreign-toplevel-list-v1.xml")
set(idleNotify "${waylandProtocols}/staging/ext-idle-notify/ext-idle-notify-v1.xml")
set(backgroundEffect "${waylandProtocols}/staging/ext-background-effect/ext-background-effect-v1.xml")
set(sessionLock "${waylandProtocols}/staging/ext-session-lock/ext-session-lock-v1.xml")
set(dataControl "${waylandProtocols}/staging/ext-data-control/ext-data-control-v1.xml")
set(protocols "${CMAKE_CURRENT_BINARY_DIR}/Protocols")
file(MAKE_DIRECTORY "${protocols}")
add_custom_command(
    OUTPUT "${protocols}/LayerShell.h" "${protocols}/LayerShell.c" "${protocols}/XDGShell.h" "${protocols}/XDGShell.c"
        "${protocols}/ScreenCopy.h" "${protocols}/ScreenCopy.c"
        "${protocols}/Backdrop.h" "${protocols}/Backdrop.c"
        "${protocols}/CardBuffers.h" "${protocols}/CardBuffers.c"
        "${protocols}/GammaControl.h" "${protocols}/GammaControl.c"
        "${protocols}/ImageCopyCapture.h" "${protocols}/ImageCopyCapture.c"
        "${protocols}/ImageCaptureSource.h" "${protocols}/ImageCaptureSource.c"
        "${protocols}/ToplevelList.h" "${protocols}/ToplevelList.c"
        "${protocols}/IdleNotify.h" "${protocols}/IdleNotify.c"
        "${protocols}/SessionLock.h" "${protocols}/SessionLock.c"
        "${protocols}/BackgroundEffect.h" "${protocols}/BackgroundEffect.c"
        "${protocols}/DataControl.h" "${protocols}/DataControl.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${layerShell}" "${protocols}/LayerShell.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${layerShell}" "${protocols}/LayerShell.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${xdgShell}" "${protocols}/XDGShell.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${xdgShell}" "${protocols}/XDGShell.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${screenCopy}" "${protocols}/ScreenCopy.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${screenCopy}" "${protocols}/ScreenCopy.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${backdrop}" "${protocols}/Backdrop.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${backdrop}" "${protocols}/Backdrop.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${cardBuffers}" "${protocols}/CardBuffers.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${cardBuffers}" "${protocols}/CardBuffers.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${gammaControl}" "${protocols}/GammaControl.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${gammaControl}" "${protocols}/GammaControl.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${copyCapture}" "${protocols}/ImageCopyCapture.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${copyCapture}" "${protocols}/ImageCopyCapture.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${captureSource}" "${protocols}/ImageCaptureSource.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${captureSource}" "${protocols}/ImageCaptureSource.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${toplevelList}" "${protocols}/ToplevelList.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${toplevelList}" "${protocols}/ToplevelList.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${idleNotify}" "${protocols}/IdleNotify.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${idleNotify}" "${protocols}/IdleNotify.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${sessionLock}" "${protocols}/SessionLock.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${sessionLock}" "${protocols}/SessionLock.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${backgroundEffect}" "${protocols}/BackgroundEffect.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${backgroundEffect}" "${protocols}/BackgroundEffect.c"
    COMMAND "${WAYLAND_SCANNER}" client-header "${dataControl}" "${protocols}/DataControl.h"
    COMMAND "${WAYLAND_SCANNER}" private-code "${dataControl}" "${protocols}/DataControl.c"
    DEPENDS "${layerShell}" "${xdgShell}" "${screenCopy}" "${backdrop}" "${cardBuffers}" "${gammaControl}" "${copyCapture}" "${captureSource}"
        "${toplevelList}" "${idleNotify}" "${sessionLock}" "${backgroundEffect}" "${dataControl}"
    VERBATIM)

add_library(DewmorphShell STATIC
    Source/Activity/ActivityController.cpp
    Source/Activity/ActivityDetails.cpp
    Source/Activity/ActivityPanel.cpp
    Source/Activity/ActivityReader.cpp
    Source/Activity/ActivityRows.cpp
    Source/Activity/ActivityViews.cpp
    Source/Activity/ActivityWindow.cpp
    Source/Activity/EnergyWatch.cpp
    Source/Activity/NetworkReader.cpp
    Source/Activity/PowerReader.cpp
    Source/Appearance/Accent.cpp
    Source/Appearance/AppearanceService.cpp
    Source/Applications/ApplicationIcon.cpp
    Source/Applications/ApplicationService.cpp
    Source/Applications/PackageService.cpp
    Source/Language/Language.cpp
    Source/Language/Spanish.cpp
    Source/Welcome/Greetings.cpp
    Source/Welcome/WelcomeAssistant.cpp
    Source/Welcome/WelcomeWindow.cpp
    Source/Audio/AudioService.cpp
    Source/Audio/ReceiverService.cpp
    Source/Audio/SoundLevels.cpp
    Source/Authorization/AuthorizationService.cpp
    Source/Authorization/AuthorizationView.cpp
    Source/Authorization/Pinentry.cpp
    Source/Bar/BarController.cpp
    Source/Bar/VolumeView.cpp
    Source/Battery/BatteryService.cpp
    Source/Bluetooth/BluetoothService.cpp
    Source/Bluetooth/DevicePicture.cpp
    Source/Calls/Calls.cpp
    Source/Calculator/Calculation.cpp
    Source/Calculator/CalculatorController.cpp
    Source/Calculator/CalculatorViews.cpp
    Source/Calculator/CalculatorWindow.cpp
    Source/Calculator/PastCalculations.cpp
    Source/Calculator/Units.cpp
    Source/Clipboard/ClipboardService.cpp
    Source/ControlCenter/ControlCenterController.cpp
    Source/ControlCenter/ControlGrid.cpp
    Source/ControlCenter/ControlLayout.cpp
    Source/ControlCenter/MediaTile.cpp
    Source/ControlCenter/MixerView.cpp
    Source/ControlCenter/PanelContent.cpp
    Source/ControlCenter/SliderRow.cpp
    Source/Display/BrightnessService.cpp
    Source/Display/IdleWatch.cpp
    Source/Display/NightLight.cpp
    Source/Drives/DriveService.cpp
    Source/Editor/EditorController.cpp
    Source/Editor/EditorWindow.cpp
    Source/Editor/FindBar.cpp
    Source/Editor/TextChanges.cpp
    Source/Editor/TextFile.cpp
    Source/Desktop/DesktopController.cpp
    Source/Desktop/DesktopWindow.cpp
    Source/Dock/DockController.cpp
    Source/Dock/DockItems.cpp
    Source/Dock/DockWindow.cpp
    Source/Files/Archives.cpp
    Source/Island/ShelfItem.cpp
    Source/Windows/DragSource.cpp
    Source/Files/FileChanges.cpp
    Source/Files/FileInfo.cpp
    Source/Files/FilePreview.cpp
    Source/Files/FileRequest.cpp
    Source/Files/FilesCommands.cpp
    Source/Files/FilesController.cpp
    Source/Files/FilesParts.cpp
    Source/Files/FilesView.cpp
    Source/Files/FilesWindow.cpp
    Source/Files/Folder.cpp
    Source/Images/ImageFile.cpp
    Source/Images/Orientation.cpp
    Source/Island/ActivityView.cpp
    Source/Island/IslandView.cpp
    Source/Island/MediaView.cpp
    Source/Island/NewsView.cpp
    Source/Island/RevealView.cpp
    Source/Island/LightRow.cpp
    Source/Launcher/LauncherView.cpp
    Source/Launcher/LaunchpadView.cpp
    Source/Lock/FaceCheck.cpp
    Source/Lock/LockScreen.cpp
    Source/Lock/LockView.cpp
    Source/Lock/Password.cpp
    Source/Lock/SignIn.cpp
    Source/Media/Artwork.cpp
    Source/Media/MediaService.cpp
    Source/Media/MediaSound.cpp
    Source/Menus/EdgeFade.cpp
    Source/Menus/MenuController.cpp
    Source/Menus/TileSymbols.cpp
    Source/Network/Addresses.cpp
    Source/Network/NetworkService.cpp
    Source/Notifications/BannersView.cpp
    Source/Notifications/CenterWidgets.cpp
    Source/Notifications/NotificationCard.cpp
    Source/Notifications/NotificationCenter.cpp
    Source/Notifications/NotificationHistory.cpp
    Source/Notifications/NotificationService.cpp
    Source/Plugins/PluginInstaller.cpp
    Source/Plugins/PluginMenuViews.cpp
    Source/Plugins/PluginService.cpp
    Source/Plugins/PluginTypes.cpp
    Source/Plugins/PluginView.cpp
    Source/Plugins/PluginWidgets.cpp
    Source/Player/PlayerController.cpp
    Source/Player/PlayerWindow.cpp
    Source/Privacy/CameraService.cpp
    Source/Screenshots/Annotations.cpp
    Source/Screenshots/CaptureBar.cpp
    Source/Screenshots/CaptureOptions.cpp
    Source/Screenshots/CaptureView.cpp
    Source/Screenshots/MarkupTools.cpp
    Source/Screenshots/MarkupView.cpp
    Source/Screenshots/MarkupWindow.cpp
    Source/Screenshots/ShapeRecognizer.cpp
    Source/Screenshots/Signature.cpp
    Source/Screenshots/SignaturePad.cpp
    Source/Screenshots/ScreenRecorder.cpp
    Source/Screenshots/ScreenshotService.cpp
    Source/Screenshots/ThumbnailView.cpp
    Source/Services/ActionService.cpp
    Source/Services/CapsLock.cpp
    Source/Services/DBus.cpp
    Source/Services/Kept.cpp
    Source/Services/Download.cpp
    Source/Services/ProcessFamily.cpp
    Source/Services/ServiceLoop.cpp
    Source/Services/SystemBus.cpp
    Source/Session/SessionService.cpp
    Source/Settings/Keyboard.cpp
    Source/Settings/ScreenSize.cpp
    Source/Settings/Programs.cpp
    Source/Settings/SettingsController.cpp
    Source/Settings/SettingsPanes.cpp
    Source/Settings/SettingsViews.cpp
    Source/Settings/SettingsWindow.cpp
    Source/Settings/ShellSettings.cpp
    Source/Settings/Shortcuts.cpp
    Source/Status/Clock.cpp
    Source/Status/StatusBar.cpp
    Source/Status/StatusBarEditing.cpp
    Source/Status/StatusIcons.cpp
    Source/Status/StatusMenus.cpp
    Source/Status/WorkspacesView.cpp
    Source/Storage/StorageController.cpp
    Source/Storage/StorageScan.cpp
    Source/Storage/StorageViews.cpp
    Source/Storage/StorageWindow.cpp
    Source/Tray/TrayService.cpp
    Source/Updates/NotesView.cpp
    Source/Updates/ReleaseNotes.cpp
    Source/Updates/UpdateService.cpp
    Source/Wallpaper/DesktopWallpaper.cpp
    Source/Wallpaper/Wallpaper.cpp
    Source/Wallpaper/WallpaperPicker.cpp
    Source/Wallpaper/WallpaperView.cpp
    Source/Windows/BackgroundBlur.cpp
    Source/Windows/BareWindow.cpp
    Source/Windows/CompositorService.cpp
    Source/Windows/FileDialog.cpp
    Source/Windows/KeyBindings.cpp
    Source/Windows/LayerWindow.cpp
    Source/Windows/LockWindow.cpp
    Source/Windows/PointerImage.cpp
    Source/Windows/ScreenList.cpp
    Source/Windows/PanelProgram.cpp
    Source/Windows/ScreenMemory.cpp
    Source/Windows/ScreenPicture.cpp
    Source/Windows/SidebarList.cpp
    Source/Windows/PageStack.cpp
    Source/Windows/WindowFrame.cpp
    Source/Windows/WindowSpace.cpp
    Source/Windows/TitleBar.cpp
    "${protocols}/LayerShell.h"
    "${protocols}/LayerShell.c"
    "${protocols}/XDGShell.c"
    "${protocols}/ScreenCopy.h"
    "${protocols}/ScreenCopy.c"
    "${protocols}/Backdrop.h"
    "${protocols}/Backdrop.c"
    "${protocols}/CardBuffers.h"
    "${protocols}/CardBuffers.c"
    "${protocols}/GammaControl.h"
    "${protocols}/GammaControl.c"
    "${protocols}/ImageCopyCapture.h"
    "${protocols}/ImageCopyCapture.c"
    "${protocols}/ImageCaptureSource.h"
    "${protocols}/ImageCaptureSource.c"
    "${protocols}/ToplevelList.h"
    "${protocols}/ToplevelList.c"
    "${protocols}/IdleNotify.h"
    "${protocols}/IdleNotify.c"
    "${protocols}/SessionLock.h"
    "${protocols}/SessionLock.c"
    "${protocols}/BackgroundEffect.h"
    "${protocols}/BackgroundEffect.c"
    "${protocols}/DataControl.h"
    "${protocols}/DataControl.c")
target_include_directories(DewmorphShell PUBLIC Source PRIVATE "${protocols}")
target_link_libraries(DewmorphShell PUBLIC Morphglass::Morphglass Morphglass::SDL SDL3::SDL3 PkgConfig::GIO
    PRIVATE Morphglass::FFmpeg PkgConfig::ARCHIVE PkgConfig::GBM PkgConfig::PAM PkgConfig::PIPEWIRE PkgConfig::PNG PkgConfig::POLKIT PkgConfig::RSVG PkgConfig::WAYLAND PkgConfig::WIREPLUMBER PkgConfig::XKBCOMMON
    CURL::libcurl)
set_target_properties(DewmorphShell PROPERTIES CXX_EXTENSIONS OFF)
# As the packages are built, for it to be seen before.
target_compile_options(DewmorphShell PRIVATE -Wformat -Werror=format-security)

add_executable(Dewmorph Source/main.cpp)
target_link_libraries(Dewmorph PRIVATE DewmorphShell)
set_target_properties(Dewmorph PROPERTIES OUTPUT_NAME dewmorph CXX_EXTENSIONS OFF)
morphglass_add_system_resources(Dewmorph)

# The files, in a program of their own beside the other one, with which it has the resources.
add_executable(DewmorphFiles Source/Files/main.cpp)
target_link_libraries(DewmorphFiles PRIVATE DewmorphShell)
set_target_properties(DewmorphFiles PROPERTIES OUTPUT_NAME dewmorph-files CXX_EXTENSIONS OFF)
add_dependencies(DewmorphFiles Dewmorph)

add_executable(DewmorphCalculator Source/Calculator/main.cpp)
target_link_libraries(DewmorphCalculator PRIVATE DewmorphShell)
set_target_properties(DewmorphCalculator PROPERTIES OUTPUT_NAME dewmorph-calculator CXX_EXTENSIONS OFF)
add_dependencies(DewmorphCalculator Dewmorph)

# What takes room in the disk.
add_executable(DewmorphStorage Source/Storage/main.cpp)
target_link_libraries(DewmorphStorage PRIVATE DewmorphShell)
set_target_properties(DewmorphStorage PROPERTIES OUTPUT_NAME dewmorph-storage CXX_EXTENSIONS OFF)
add_dependencies(DewmorphStorage Dewmorph)

# A text in a window.
add_executable(DewmorphEditor Source/Editor/main.cpp)
target_link_libraries(DewmorphEditor PRIVATE DewmorphShell)
set_target_properties(DewmorphEditor PROPERTIES OUTPUT_NAME dewmorph-editor CXX_EXTENSIONS OFF)
add_dependencies(DewmorphEditor Dewmorph)

# The pictures and the documents. Apart from the rest, since Poppler is under the GPL and so is what has it.
pkg_check_modules(POPPLER REQUIRED IMPORTED_TARGET poppler-glib)
pkg_check_modules(GLYCIN REQUIRED IMPORTED_TARGET glycin-2)
add_library(DewmorphDocuments STATIC
    Source/Viewer/Document.cpp
    Source/Viewer/SheetsView.cpp
    Source/Viewer/ThumbnailsView.cpp
    Source/Viewer/ViewerController.cpp
    Source/Viewer/ViewerWindow.cpp)
target_link_libraries(DewmorphDocuments PUBLIC DewmorphShell PRIVATE PkgConfig::POPPLER PkgConfig::GLYCIN)
set_target_properties(DewmorphDocuments PROPERTIES CXX_EXTENSIONS OFF)
add_executable(DewmorphViewer Source/Viewer/main.cpp)
target_link_libraries(DewmorphViewer PRIVATE DewmorphDocuments)
set_target_properties(DewmorphViewer PROPERTIES OUTPUT_NAME dewmorph-viewer CXX_EXTENSIONS OFF)
add_dependencies(DewmorphViewer Dewmorph)

# A video in a window.
add_executable(DewmorphPlayer Source/Player/main.cpp)
target_link_libraries(DewmorphPlayer PRIVATE DewmorphShell)
set_target_properties(DewmorphPlayer PROPERTIES OUTPUT_NAME dewmorph-player CXX_EXTENSIONS OFF)
add_dependencies(DewmorphPlayer Dewmorph)

# Bundled out-of-process plugin: system resource monitor in the menu bar.
add_executable(DewmorphPluginStats
    Plugins/SystemStats/StatsReader.cpp
    Plugins/SystemStats/main.cpp)
target_compile_features(DewmorphPluginStats PRIVATE cxx_std_20)
target_link_libraries(DewmorphPluginStats PRIVATE ${CMAKE_DL_LIBS})
target_compile_options(DewmorphPluginStats PRIVATE -Wformat -Werror=format-security)
set_target_properties(DewmorphPluginStats PROPERTIES
    OUTPUT_NAME dewmorph-plugin-stats
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/plugins/system-stats"
    CXX_EXTENSIONS OFF)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/Plugins/SystemStats/plugin.json"
    "${CMAKE_CURRENT_BINARY_DIR}/plugins/system-stats/plugin.json"
    COPYONLY)
add_dependencies(Dewmorph DewmorphPluginStats)

# Bundled out-of-process plugin: Awake (systemd-logind lid/sleep inhibitor) and its JSON CLI.
add_executable(DewmorphPluginAwake
    Plugins/Awake/AwakeEngine.cpp
    Plugins/Awake/main.cpp)
target_compile_features(DewmorphPluginAwake PRIVATE cxx_std_20)
target_link_libraries(DewmorphPluginAwake PRIVATE PkgConfig::GIO)
target_compile_options(DewmorphPluginAwake PRIVATE -Wformat -Werror=format-security)
set_target_properties(DewmorphPluginAwake PROPERTIES
    OUTPUT_NAME dewmorph-plugin-awake
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/plugins/awake"
    CXX_EXTENSIONS OFF)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/Plugins/Awake/plugin.json"
    "${CMAKE_CURRENT_BINARY_DIR}/plugins/awake/plugin.json"
    COPYONLY)
add_executable(DewmorphAwakeCLI Plugins/Awake/cli.cpp)
target_compile_features(DewmorphAwakeCLI PRIVATE cxx_std_20)
target_compile_options(DewmorphAwakeCLI PRIVATE -Wformat -Werror=format-security)
set_target_properties(DewmorphAwakeCLI PROPERTIES OUTPUT_NAME dewmorph-awake CXX_EXTENSIONS OFF)
add_dependencies(Dewmorph DewmorphPluginAwake DewmorphAwakeCLI)

# Bundled out-of-process plugin: CodexBar, in Python.
add_custom_target(DewmorphPluginCodexBar
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/Plugins/CodexBar" "${CMAKE_CURRENT_BINARY_DIR}/plugins/codexbar")
add_dependencies(Dewmorph DewmorphPluginCodexBar)

enable_testing()
add_executable(DewmorphTests EXCLUDE_FROM_ALL Tests/BarTests.cpp)
target_link_libraries(DewmorphTests PRIVATE DewmorphDocuments)
# The kit's scene for tests, which goes through time and takes a pointer as its hosts do.
target_include_directories(DewmorphTests PRIVATE "${DEWMORPH_MORPHGLASS}")
set_target_properties(DewmorphTests PROPERTIES CXX_EXTENSIONS OFF)
add_test(NAME DewmorphTests COMMAND DewmorphTests)
add_test(NAME CodexBarTests COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/Tests/CodexBarTests.py")

# For a package: the program and what it draws with stay together, as it looks for it beside itself.
install(TARGETS Dewmorph RUNTIME DESTINATION lib/dewmorph)
install(FILES "$<TARGET_FILE_DIR:Dewmorph>/Morphglass.resources" DESTINATION lib/dewmorph)
# What installs the updates and the applications, as the administrator.
install(PROGRAMS packaging/updates/dewmorph-update packaging/updates/dewmorph-package DESTINATION lib/dewmorph)
install(FILES packaging/updates/dewmorph-update.service packaging/updates/dewmorph-package@.service
    DESTINATION lib/systemd/system)
# The wallpapers, beside the program too, wherever it is built.
install(DIRECTORY Wallpapers/ DESTINATION lib/dewmorph/wallpapers)
file(CREATE_LINK "${CMAKE_CURRENT_SOURCE_DIR}/Wallpapers" "${CMAKE_CURRENT_BINARY_DIR}/wallpapers" SYMBOLIC)
# The drawings of the devices, in the same way.
install(DIRECTORY Devices/ DESTINATION lib/dewmorph/devices)
file(CREATE_LINK "${CMAKE_CURRENT_SOURCE_DIR}/Devices" "${CMAKE_CURRENT_BINARY_DIR}/devices" SYMBOLIC)
# Bundled plugins.
install(TARGETS DewmorphPluginStats RUNTIME DESTINATION lib/dewmorph/plugins/system-stats)
install(FILES Plugins/SystemStats/plugin.json DESTINATION lib/dewmorph/plugins/system-stats)
install(TARGETS DewmorphPluginAwake RUNTIME DESTINATION lib/dewmorph/plugins/awake)
install(FILES Plugins/Awake/plugin.json DESTINATION lib/dewmorph/plugins/awake)
install(DIRECTORY Plugins/CodexBar/ DESTINATION lib/dewmorph/plugins/codexbar USE_SOURCE_PERMISSIONS
    PATTERN update.py EXCLUDE PATTERN __pycache__ EXCLUDE)
install(TARGETS DewmorphAwakeCLI RUNTIME DESTINATION lib/dewmorph)
