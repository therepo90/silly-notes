cmake_minimum_required(VERSION 3.28)

project(sillynotes VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Prebuilt Qt in deps/ (scripts/deps.sh); the presets point CMAKE_PREFIX_PATH there (ADR 0002).
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Svg Sql Multimedia Test)

qt_standard_project_setup()
enable_testing()

if(MSVC)
    # Warnings are errors (global rules, "C++ code"); Qlementine sets its own flags.
    add_compile_options(/W4 /WX /permissive- /utf-8)
    add_compile_options($<$<CONFIG:Release>:/Zi>)
    add_link_options($<$<CONFIG:Release>:/DEBUG> $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF>)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

# Qlementine 1.6.0 (MIT): the modern QStyle, Inter font and unified title bar (ADR 0006). Built from its source
# release in deps/ (scripts/deps.sh) as a static library; its sandbox and showcase apps stay off.
set(QLEMENTINE_SANDBOX OFF CACHE BOOL "" FORCE)
set(QLEMENTINE_SHOWCASE OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
add_subdirectory(deps/qlementine-1.6.0 "${CMAKE_BINARY_DIR}/qlementine" EXCLUDE_FROM_ALL)

# Core: storage, note text, documents, PDF, attachments. No widgets, so most tests need no window.
add_library(sillynotes_core STATIC
    src/core/AppLog.cpp
    src/core/LogCategories.cpp
    src/core/ResourceMonitor.cpp
    src/core/AttachmentCard.cpp
    src/core/AttachmentStore.cpp
    src/core/CodeHighlighter.cpp
    src/core/NoteDocument.cpp
    src/core/NoteStore.cpp
    src/core/NoteText.cpp
    src/core/PdfExporter.cpp
    src/core/TextFileImport.cpp
    src/core/VideoThumbnailer.cpp
)
target_include_directories(sillynotes_core PUBLIC src)
target_link_libraries(sillynotes_core PUBLIC Qt6::Core Qt6::Gui Qt6::Sql Qt6::Multimedia)

# Platform code behind small interfaces (ResourceSampler, CrashHandler): the only place with OS calls.
if(WIN32)
    add_library(sillynotes_platform STATIC src/platform/ResourceSampler.win.cpp src/platform/CrashHandler.win.cpp
        src/platform/PrivateFolder.win.cpp)
    target_link_libraries(sillynotes_platform PRIVATE dbghelp psapi advapi32)
else()
    add_library(sillynotes_platform STATIC
        src/platform/ResourceSampler.generic.cpp src/platform/CrashHandler.generic.cpp
        src/platform/PrivateFolder.generic.cpp)
endif()
target_link_libraries(sillynotes_platform PUBLIC sillynotes_core)

add_library(sillynotes_ui STATIC
    src/ui/AboutDialog.cpp
    src/ui/AppIcon.cpp
    src/ui/Icons.cpp
    src/ui/InterfaceZoom.cpp
    src/ui/EditorFormatting.cpp
    src/ui/MainWindow.cpp
    src/ui/NoteEditor.cpp
    src/ui/NotePicture.cpp
    src/ui/NoteTree.cpp
    src/ui/ResourceOverlay.cpp
    src/ui/SettingsDialog.cpp
    src/ui/ShortcutsDialog.cpp
    src/ui/Theme.cpp
)
target_link_libraries(sillynotes_ui PUBLIC sillynotes_core Qt6::Widgets Qt6::Svg qlementine)
# Lucide icons (ISC, assets/icons/LICENSE-lucide.txt), only the ones the UI uses.
file(GLOB SILLYNOTES_ICONS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/*.svg")
qt_add_resources(sillynotes_ui "icons" PREFIX "/" FILES ${SILLYNOTES_ICONS})

set(SILLYNOTES_APP_SOURCES src/app/main.cpp)
if(WIN32)
    # The icon Explorer shows for SillyNotes.exe (the window icon comes from AppIcon at run time).
    list(APPEND SILLYNOTES_APP_SOURCES src/app/sillynotes.rc)
endif()
qt_add_executable(sillynotes WIN32 MACOSX_BUNDLE ${SILLYNOTES_APP_SOURCES})
target_link_libraries(sillynotes PRIVATE sillynotes_ui sillynotes_platform)
target_compile_definitions(sillynotes PRIVATE SILLYNOTES_VERSION="${PROJECT_VERSION}")
set_target_properties(sillynotes PROPERTIES OUTPUT_NAME SillyNotes)

# Writes the icon drawn in code (AppIcon) to a PNG preview or an .ico.
qt_add_executable(sillynotes-icon-export src/app/IconExport.main.cpp)
target_link_libraries(sillynotes-icon-export PRIVATE sillynotes_ui)

set(SILLYNOTES_QT_BIN_DIR "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}")

if(WIN32)
    # Make the build directory runnable: Qt DLLs and plugins (platform, sqlite, multimedia) via windeployqt.
    add_custom_command(TARGET sillynotes POST_BUILD
        COMMAND "${SILLYNOTES_QT_BIN_DIR}/windeployqt.exe" --no-translations --no-compiler-runtime
            --no-system-d3d-compiler --no-opengl-sw --verbose 0 "$<TARGET_FILE:sillynotes>"
        VERBATIM
    )
endif()

# A test lives next to the code it tests: Thing.cpp -> Thing.test.cpp. Every test runs on Qt's offscreen platform,
# so none shows a window on the desktop.
function(sillynotes_add_test name source)
    qt_add_executable(${name} ${source} src/testing/NoErrorDialogs.cpp)
    target_link_libraries(${name} PRIVATE sillynotes_ui Qt6::Test)
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    target_compile_definitions(${name} PRIVATE
        SILLYNOTES_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src/testing/fixtures")
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:${SILLYNOTES_QT_BIN_DIR};QT_QPA_PLATFORM=set:offscreen;QT_PLUGIN_PATH=set:${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}")
endfunction()

sillynotes_add_test(AppLogTest src/core/AppLog.test.cpp)
sillynotes_add_test(AttachmentStoreTest src/core/AttachmentStore.test.cpp)
sillynotes_add_test(ResourceMonitorTest src/core/ResourceMonitor.test.cpp)
sillynotes_add_test(PrivateFolderTest src/platform/PrivateFolder.test.cpp)
target_link_libraries(PrivateFolderTest PRIVATE sillynotes_platform)
sillynotes_add_test(NoteDocumentTest src/core/NoteDocument.test.cpp)
sillynotes_add_test(NoteStoreTest src/core/NoteStore.test.cpp)
sillynotes_add_test(NoteTextTest src/core/NoteText.test.cpp)
sillynotes_add_test(PdfExporterTest src/core/PdfExporter.test.cpp)
sillynotes_add_test(TextFileImportTest src/core/TextFileImport.test.cpp)
sillynotes_add_test(AboutDialogTest src/ui/AboutDialog.test.cpp)
sillynotes_add_test(AppIconTest src/ui/AppIcon.test.cpp)
sillynotes_add_test(InterfaceZoomTest src/ui/InterfaceZoom.test.cpp)
sillynotes_add_test(ShortcutsDialogTest src/ui/ShortcutsDialog.test.cpp)
sillynotes_add_test(NoteEditorTest src/ui/NoteEditor.test.cpp)
sillynotes_add_test(MainWindowIntegrationTest src/ui/MainWindow.integration.test.cpp)
