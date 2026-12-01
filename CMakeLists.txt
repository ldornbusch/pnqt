cmake_minimum_required(VERSION 3.21)
project(pnqt VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network Core5Compat)
if(LINUX)
    find_package(Qt6 6.4 REQUIRED COMPONENTS DBus)
endif()

add_subdirectory(third_party)

# Core library: everything except main(), so tests can link it.
add_library(pnqt_core STATIC
    src/app/MainWindow.cpp          src/app/MainWindow.h
    src/app/WindowFrame.cpp         src/app/WindowFrame.h
    src/app/OpenFilesPane.cpp       src/app/OpenFilesPane.h
    src/app/CommandLine.cpp         src/app/CommandLine.h
    src/app/MdiBackground.cpp       src/app/MdiBackground.h
    src/app/FocusMode.cpp           src/app/FocusMode.h
    src/app/WindowArranger.cpp      src/app/WindowArranger.h
    src/app/AboutDialog.cpp         src/app/AboutDialog.h
    src/session/SessionStore.cpp    src/session/SessionStore.h
    src/session/SessionManager.cpp  src/session/SessionManager.h
    src/mcp/McpServer.cpp           src/mcp/McpServer.h
    src/mcp/McpTools.cpp            src/mcp/McpTools.h
    src/mcp/McpWriteTools.cpp
    src/mcp/Patch.cpp               src/mcp/Patch.h
    src/guidance/Guidance.cpp       src/guidance/Guidance.h
    src/app/SingleInstance.cpp      src/app/SingleInstance.h
    src/app/FileBrowserPane.cpp     src/app/FileBrowserPane.h
    src/app/DocumentTabBar.cpp      src/app/DocumentTabBar.h
    src/app/RecentFiles.cpp         src/app/RecentFiles.h
    src/editor/EditorCommands.cpp   src/editor/EditorCommands.h
    src/editor/EditorView.cpp       src/editor/EditorView.h
    src/editor/Minimap.cpp          src/editor/Minimap.h
    src/features/FindDialog.cpp     src/features/FindDialog.h
    src/projects/ProjectTemplate.cpp src/projects/ProjectTemplate.h
    src/projects/Project.cpp        src/projects/Project.h
    src/projects/ProjectsPane.cpp   src/projects/ProjectsPane.h
    src/clips/ClipSession.cpp       src/clips/ClipSession.h
    src/clips/ClipsPane.cpp         src/clips/ClipsPane.h
    src/clips/TextClips.cpp         src/clips/TextClips.h
    src/tools/Output.cpp            src/tools/Output.h
    src/tools/Tool.cpp              src/tools/Tool.h
    src/tools/ToolDialogs.cpp       src/tools/ToolDialogs.h
    src/tools/ToolRunner.cpp        src/tools/ToolRunner.h
    src/tools/Scripts.cpp           src/tools/Scripts.h
    src/tools/ScriptsPane.cpp       src/tools/ScriptsPane.h
    src/diff/CompareDialog.cpp      src/diff/CompareDialog.h
    src/diff/DiffLayout.cpp         src/diff/DiffLayout.h
    src/diff/OverviewBar.cpp        src/diff/OverviewBar.h
    src/diff/DiffWindow.cpp         src/diff/DiffWindow.h
    src/features/FileReplace.cpp    src/features/FileReplace.h
    src/features/FileSearch.cpp     src/features/FileSearch.h
    src/features/FindResultsPane.cpp src/features/FindResultsPane.h
    src/features/LineDiff.cpp       src/features/LineDiff.h
    src/features/OverlaySession.cpp src/features/OverlaySession.h
    src/features/QuickFindBar.cpp   src/features/QuickFindBar.h
    src/features/Search.cpp         src/features/Search.h
    src/features/Regex.cpp          src/features/Regex.h
    src/features/Tags.cpp           src/features/Tags.h
    src/features/TagsPane.cpp       src/features/TagsPane.h
    src/features/JumpToDialog.cpp   src/features/JumpToDialog.h
    src/editor/EditorChild.cpp      src/editor/EditorChild.h
    src/editor/TextFile.cpp         src/editor/TextFile.h
    src/schemes/Scheme.cpp          src/schemes/Scheme.h
    src/schemes/Theme.cpp           src/schemes/Theme.h
    src/schemes/PnSchemeImport.cpp  src/schemes/PnSchemeImport.h
    src/schemes/lexers/Lexers.cpp   src/schemes/lexers/Lexers.h
    src/schemes/lexers/LexVelocity.cpp
    src/schemes/SchemeRegistry.cpp  src/schemes/SchemeRegistry.h
    src/schemes/StyleApplier.cpp    src/schemes/StyleApplier.h
    src/schemes/ThemeManager.cpp    src/schemes/ThemeManager.h
    src/prefs/Registry.cpp          src/prefs/Registry.h
    src/prefs/Options.cpp
    src/prefs/PreferencesDialog.cpp src/prefs/PreferencesDialog.h
    src/prefs/Keymap.cpp            src/prefs/Keymap.h
    src/prefs/KeyboardPage.cpp      src/prefs/KeyboardPage.h
    src/prefs/StylesPage.cpp        src/prefs/StylesPage.h
    src/settings/Settings.cpp       src/settings/Settings.h)
set_target_properties(pnqt_core PROPERTIES AUTOMOC ON)

# Built-in schemes, themes and text clips (from PN 2.4, BSD), compiled in as
# :/schemes/*.toml, :/themes/*.toml and :/clips/<scheme>/*.clips.
file(GLOB PNQT_DATA CONFIGURE_DEPENDS
    data/schemes/*.toml data/themes/*.toml data/clips/*/*.clips data/projects/*.pnpt)
qt_add_resources(pnqt_core pnqt_data PREFIX / BASE ${CMAKE_CURRENT_SOURCE_DIR}/data
    FILES ${PNQT_DATA})
# Help > About: the legend on the scroll (:/about/the-legend-of-mdi.md).
qt_add_resources(pnqt_core pnqt_about PREFIX /about BASE ${CMAKE_CURRENT_SOURCE_DIR}/docs/images
    FILES docs/images/the-legend-of-mdi.md)
target_include_directories(pnqt_core PUBLIC src)
# Our own lexers (src/schemes/lexers) use Lexilla's lexlib.
target_include_directories(pnqt_core PRIVATE third_party/lexilla/lexlib)
target_compile_definitions(pnqt_core PUBLIC PNQT_VERSION="${PROJECT_VERSION}")
target_link_libraries(pnqt_core PUBLIC Qt6::Widgets Qt6::Network scintilla lexilla PRIVATE tomlplusplus)
if(LINUX)
    target_link_libraries(pnqt_core PRIVATE Qt6::DBus)
    # Optional: dark title bars on X11 (Qt itself already depends on libxcb).
    find_path(XCB_INCLUDE_DIR xcb/xcb.h)
    find_library(XCB_LIBRARY xcb)
    if(XCB_INCLUDE_DIR AND XCB_LIBRARY)
        target_include_directories(pnqt_core PRIVATE ${XCB_INCLUDE_DIR})
        target_link_libraries(pnqt_core PRIVATE ${XCB_LIBRARY})
        target_compile_definitions(pnqt_core PRIVATE PNQT_HAVE_XCB)
    endif()
endif()
if(WIN32)
    target_link_libraries(pnqt_core PRIVATE dwmapi)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pnqt_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(pnqt WIN32 src/main.cpp)
target_link_libraries(pnqt PRIVATE pnqt_core)

option(PNQT_BUILD_TESTS "Build unit tests" ON)
if(PNQT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
