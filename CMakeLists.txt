cmake_minimum_required(VERSION 3.21)
project(pnqt VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network PrintSupport Core5Compat LinguistTools)
# CMake's own LINUX variable only exists from 3.25 on.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(PNQT_LINUX ON)
endif()
if(PNQT_LINUX)
    find_package(Qt6 6.4 REQUIRED COMPONENTS DBus)
endif()

if(MSVC)
    # Sources are UTF-8; standard conformance like GCC/Clang.
    add_compile_options(/utf-8 /permissive- /Zc:__cplusplus)
endif()

add_subdirectory(third_party)

# Core library: everything except main(), so tests can link it.
add_library(pnqt_core STATIC
    src/app/MainWindow.cpp          src/app/MainWindow.h            src/app/MainWindowParts.h
    src/app/Icons.h
    src/app/MainWindowCommands.cpp
    src/app/MainWindowPanes.cpp
    src/app/MainWindowSearch.cpp
    src/app/MainWindowTools.cpp
    src/app/MainWindowProjects.cpp
    src/app/WindowFrame.cpp         src/app/WindowFrame.h
    src/app/OpenFilesPane.cpp       src/app/OpenFilesPane.h
    src/app/CommandLine.cpp         src/app/CommandLine.h
    src/app/MdiBackground.cpp       src/app/MdiBackground.h
    src/app/FocusMode.cpp           src/app/FocusMode.h
    src/app/CommandText.cpp         src/app/CommandText.h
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
    src/app/SaveModifiedDialog.cpp  src/app/SaveModifiedDialog.h
    src/app/ToolbarDialog.cpp       src/app/ToolbarDialog.h
    src/app/RecentFiles.cpp         src/app/RecentFiles.h
    src/editor/EditorCommands.cpp   src/editor/EditorCommands.h
    src/editor/EditorView.cpp       src/editor/EditorView.h
    src/editor/Minimap.cpp          src/editor/Minimap.h
    src/editor/ByteView.cpp         src/editor/ByteView.h
    src/editor/CharInfo.cpp         src/editor/CharInfo.h
    src/features/EncodingFixes.cpp  src/features/EncodingFixes.h
    src/editor/Fade.cpp             src/editor/Fade.h
    src/editor/EditorStyle.cpp      src/editor/EditorStyle.h
    src/editor/ScrollWidth.cpp      src/editor/ScrollWidth.h
    src/editor/MiniToolBar.cpp      src/editor/MiniToolBar.h
    src/editor/CommandBar.cpp       src/editor/CommandBar.h
    src/editor/Printing.cpp         src/editor/Printing.h
    src/editor/Exporter.cpp         src/editor/Exporter.h
    src/app/PageSetupDialog.cpp     src/app/PageSetupDialog.h
    src/app/FileAssociations.cpp src/app/FileAssociations.h
    src/app/IntegrationPage.cpp     src/app/IntegrationPage.h
    src/app/FileDialogs.cpp         src/app/FileDialogs.h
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
    src/features/Follow.cpp         src/features/Follow.h
    src/features/HighlightPatterns.cpp src/features/HighlightPatterns.h
    src/features/OverlaySession.cpp src/features/OverlaySession.h
    src/features/QuickFindBar.cpp   src/features/QuickFindBar.h
    src/features/Search.cpp         src/features/Search.h
    src/features/Regex.cpp          src/features/Regex.h
    src/features/Tags.cpp           src/features/Tags.h
    src/features/TagsPane.cpp       src/features/TagsPane.h
    src/features/JumpToDialog.cpp   src/features/JumpToDialog.h
    src/features/NavHistory.cpp     src/features/NavHistory.h
    src/editor/EditorChild.cpp      src/editor/EditorChild.h
    src/editor/SnapshotOpacityEffect.cpp src/editor/SnapshotOpacityEffect.h
    src/editor/TextFile.cpp         src/editor/TextFile.h
    src/schemes/Scheme.cpp          src/schemes/Scheme.h
    src/schemes/Theme.cpp           src/schemes/Theme.h
    src/schemes/PnSchemeImport.cpp  src/schemes/PnSchemeImport.h
    src/schemes/lexers/Lexers.cpp   src/schemes/lexers/Lexers.h
    src/schemes/lexers/LexVelocity.cpp
    src/schemes/lexers/LexLog.cpp
    src/schemes/SchemeRegistry.cpp  src/schemes/SchemeRegistry.h
    src/schemes/StyleApplier.cpp    src/schemes/StyleApplier.h
    src/schemes/FileAssoc.cpp       src/schemes/FileAssoc.h
    src/schemes/ThemeManager.cpp    src/schemes/ThemeManager.h
    src/prefs/Registry.cpp          src/prefs/Registry.h
    src/prefs/Options.cpp
    src/prefs/PreferencesDialog.cpp src/prefs/PreferencesDialog.h
    src/prefs/PairListPage.cpp      src/prefs/PairListPage.h
    src/prefs/SchemeOptionsPage.cpp src/prefs/SchemeOptionsPage.h
    src/prefs/Keymap.cpp            src/prefs/Keymap.h
    src/prefs/KeyboardPage.cpp      src/prefs/KeyboardPage.h
    src/prefs/StylesPage.cpp        src/prefs/StylesPage.h
    src/prefs/ColourPair.cpp        src/prefs/ColourPair.h
    src/help/HelpIndex.cpp          src/help/HelpIndex.h
    src/help/HelpWindow.cpp         src/help/HelpWindow.h
    src/help/HelpContext.cpp        src/help/HelpContext.h
    src/settings/Settings.cpp       src/settings/Settings.h
    src/app/Translation.cpp         src/app/Translation.h)
set_target_properties(pnqt_core PROPERTIES AUTOMOC ON)

# Built-in schemes, themes and text clips (from PN 2.4, BSD: its notice is
# in THIRD-PARTY-NOTICES.txt), compiled in as
# :/schemes/*.toml, :/themes/*.toml and :/clips/<scheme>/*.clips, and the
# application icon as :/icons/pnqt-<size>.png (data/icons/render.sh).
file(GLOB PNQT_DATA CONFIGURE_DEPENDS
    data/schemes/*.toml data/themes/*.toml data/clips/*/*.clips data/projects/*.pnpt data/icons/pnqt-*.png data/unicode/names.z)
qt_add_resources(pnqt_core pnqt_data PREFIX / BASE ${CMAKE_CURRENT_SOURCE_DIR}/data
    FILES ${PNQT_DATA})
# Help > About: the legend on the scroll (:/about/the-legend-of-mdi.md).
qt_add_resources(pnqt_core pnqt_about PREFIX /about BASE ${CMAKE_CURRENT_SOURCE_DIR}/docs/images
    FILES docs/images/the-legend-of-mdi.md)
# Help > About > Licences: our licence, the notices of what is built in or
# shipped along, and the licence texts Qt asks for (:/licenses/...).
qt_add_resources(pnqt_core pnqt_licenses PREFIX /licenses BASE ${CMAKE_CURRENT_SOURCE_DIR}
    FILES LICENSE THIRD-PARTY-NOTICES.txt licenses/LGPL-3.0.txt licenses/GPL-3.0.txt)
# The help (Help > Contents, F1, MCP): docs/help/<language>/**/*.md as
# :/help/<language>/..., the same files the wiki is made from.
file(GLOB_RECURSE PNQT_HELP CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/docs/help
    docs/help/*.md docs/help/*.png)
list(TRANSFORM PNQT_HELP PREPEND docs/help/)
qt_add_resources(pnqt_core pnqt_help PREFIX /help BASE ${CMAKE_CURRENT_SOURCE_DIR}/docs/help
    FILES ${PNQT_HELP})
target_include_directories(pnqt_core PUBLIC src)
# Our own lexers (src/schemes/lexers) use Lexilla's lexlib.
target_include_directories(pnqt_core PRIVATE third_party/lexilla/lexlib)
# PNQT_VERSION in a generated header (rewritten only when the version
# changes), not a compile definition that would rebuild everything.
configure_file(src/app/pnqt_version.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/pnqt_version.h @ONLY)
target_include_directories(pnqt_core PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(pnqt_core PUBLIC Qt6::Widgets Qt6::Network Qt6::PrintSupport scintilla lexilla PRIVATE tomlplusplus)
if(PNQT_LINUX)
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
    # M_PI from <cmath>; no min/max macros from <windows.h>.
    target_compile_definitions(pnqt_core PUBLIC _USE_MATH_DEFINES NOMINMAX)
endif()
# Warnings for our own code (not the vendored libraries): the library, the
# program and the tests, with every compiler. PNQT_WERROR makes them errors
# (the CI builds do).
option(PNQT_WERROR "Treat compiler warnings in PN-Qt's own code as errors" OFF)
function(pnqt_warnings target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic $<$<BOOL:${PNQT_WERROR}>:-Werror>)
    elseif(MSVC)
        # 4127: conditional expression is constant (Qt's own macros).
        target_compile_options(${target} PRIVATE /W4 /wd4127 $<$<BOOL:${PNQT_WERROR}>:/WX>)
    endif()
endfunction()
# -DPNQT_SANITIZE=ON: address and undefined-behaviour checks in everything
# (GCC and Clang), for the test run of the CI.
option(PNQT_SANITIZE "Build with AddressSanitizer and UBSan" OFF)
if(PNQT_SANITIZE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()
pnqt_warnings(pnqt_core)

add_executable(pnqt WIN32 src/main.cpp)
target_link_libraries(pnqt PRIVATE pnqt_core)
pnqt_warnings(pnqt)
if(WIN32)
    # The icon of pnqt.exe and its version details.
    set(PNQT_ICO "${CMAKE_CURRENT_SOURCE_DIR}/data/windows/pnqt.ico")
    configure_file(data/windows/pnqt.rc.in ${CMAKE_CURRENT_BINARY_DIR}/pnqt.rc @ONLY)
    target_sources(pnqt PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/pnqt.rc)
endif()

# Translations of the interface (translations/README.md): every tr() text in
# the sources goes into translations/pnqt_<language>.ts; translate with Qt
# Linguist. `cmake --build build --target update_translations` collects new
# texts, the build compiles the .ts files into :/i18n/pnqt_<language>.qm.
qt_add_translations(pnqt_core TS_FILES translations/pnqt_de.ts RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -no-obsolete -locations relative)

# Install and packages (.github/workflows/build.yml): the program, and on
# Linux the menu entry and icon; CPack makes the .deb and the .rpm. The Arch
# package is made by packaging/arch/PKGBUILD.
include(GNUInstallDirs)
install(TARGETS pnqt RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(PNQT_LINUX)
    # The name the program announces (main.cpp, FileAssociations): windows
    # find their menu entry and icon through it on Wayland.
    install(FILES data/linux/pn-qt.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES data/linux/io.github.ldornbusch.pnqt.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
    install(FILES data/icons/pnqt.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    foreach(size 16 24 32 48 64 128 256)
        install(FILES data/icons/pnqt-${size}.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
                RENAME pnqt.png)
    endforeach()
    install(FILES LICENSE README.md THIRD-PARTY-NOTICES.txt licenses/LGPL-3.0.txt licenses/GPL-3.0.txt
        DESTINATION ${CMAKE_INSTALL_DOCDIR})
    install(FILES data/linux/copyright DESTINATION ${CMAKE_INSTALL_DOCDIR})
endif()
set(CPACK_PACKAGE_NAME pnqt)
set(CPACK_PACKAGE_VENDOR "ldornbusch")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Cute Programmer's Notepad: a text editor for programmers")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/ldornbusch/pnqt")
set(CPACK_RESOURCE_FILE_LICENSE ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE)
set(CPACK_PACKAGE_CONTACT "Lutz Dornbusch <ldornbusch@users.noreply.github.com>")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${CPACK_PACKAGE_CONTACT}")
set(CPACK_DEBIAN_PACKAGE_SECTION editors)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)   # Qt and other libraries from dpkg-shlibdeps
set(CPACK_DEBIAN_PACKAGE_DEPENDS "qt6-qpa-plugins")   # the X11/xcb platform plugin
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, universal-ctags")
# Fedora: the libraries are found by rpm itself.
set(CPACK_RPM_PACKAGE_LICENSE "BSD-3-Clause")
set(CPACK_RPM_PACKAGE_GROUP "Applications/Editors")
set(CPACK_RPM_PACKAGE_DESCRIPTION "PN-Qt, the Cute Programmer's Notepad: a text editor for programmers with real
MDI windows, a rewrite of Programmer's Notepad 2.4 with Qt 6 and Scintilla.")
set(CPACK_RPM_PACKAGE_SUGGESTS "ctags")
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)    # pnqt-<version>-<release>.<dist>.<arch>.rpm
set(CPACK_RPM_PACKAGE_RELEASE_DIST ON)
# Folders that belong to the system, not to this package.
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
    /usr/share/applications /usr/share/metainfo /usr/share/doc /usr/share/icons /usr/share/icons/hicolor
    /usr/share/icons/hicolor/scalable /usr/share/icons/hicolor/scalable/apps)
foreach(size 16 24 32 48 64 128 256)
    list(APPEND CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
        /usr/share/icons/hicolor/${size}x${size} /usr/share/icons/hicolor/${size}x${size}/apps)
endforeach()
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)  # pnqt_<version>_<arch>.deb
include(CPack)

option(PNQT_BUILD_TESTS "Build unit tests" ON)
if(PNQT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
