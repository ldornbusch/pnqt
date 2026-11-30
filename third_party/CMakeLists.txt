# Vendored third-party code. See each directory's License/LICENSE file.
#   scintilla/    Scintilla 5.6.9 (src, include, qt/ScintillaEditBase)
#   lexilla/      Lexilla 5.5.5 (lexers, lexlib, src/Lexilla.cxx)
#   tomlplusplus/ toml++ 3.4.0 (single header)

# ---------------------------------------------------------------- Lexilla
file(GLOB LEXILLA_LEXERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lexilla/lexers/*.cxx)
file(GLOB LEXILLA_LEXLIB CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lexilla/lexlib/*.cxx)
add_library(lexilla STATIC
    lexilla/src/Lexilla.cxx ${LEXILLA_LEXERS} ${LEXILLA_LEXLIB})
target_include_directories(lexilla
    PUBLIC  lexilla/include scintilla/include
    PRIVATE lexilla/lexlib)
target_compile_definitions(lexilla PRIVATE LEXILLA_NO_EXPORT)
set_target_properties(lexilla PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------- Scintilla (Qt port)
file(GLOB SCINTILLA_CORE CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/scintilla/src/*.cxx)
add_library(scintilla STATIC
    ${SCINTILLA_CORE}
    scintilla/qt/ScintillaEditBase/PlatQt.cpp
    scintilla/qt/ScintillaEditBase/ScintillaQt.cpp
    scintilla/qt/ScintillaEditBase/ScintillaEditBase.cpp
    scintilla/qt/ScintillaEditBase/PlatQt.h
    scintilla/qt/ScintillaEditBase/ScintillaQt.h
    scintilla/qt/ScintillaEditBase/ScintillaEditBase.h)
set_target_properties(scintilla PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)
target_include_directories(scintilla
    PUBLIC  scintilla/include scintilla/src scintilla/qt/ScintillaEditBase)
# EXPORT_IMPORT_API is empty for a static build on every platform.
target_compile_definitions(scintilla
    PUBLIC  SCINTILLA_QT=1 "EXPORT_IMPORT_API="
    PRIVATE MAKING_LIBRARY=1)
target_link_libraries(scintilla PUBLIC Qt6::Widgets Qt6::Core5Compat)

# ---------------------------------------------------------------- toml++
add_library(tomlplusplus INTERFACE)
target_include_directories(tomlplusplus SYSTEM INTERFACE tomlplusplus)
# Exceptions off: parse errors are returned as toml::parse_result.
target_compile_definitions(tomlplusplus INTERFACE TOML_EXCEPTIONS=0)
