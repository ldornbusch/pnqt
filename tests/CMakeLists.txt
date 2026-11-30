find_package(Qt6 REQUIRED COMPONENTS Test)

function(pnqt_test name)
    add_executable(${name} ${name}.cpp)
    set_target_properties(${name} PROPERTIES AUTOMOC ON)
    target_link_libraries(${name} PRIVATE pnqt_core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    # No display needed; keep user config out of the way.
    set_tests_properties(${name} PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;PNQT_CONFIG_DIR=${CMAKE_CURRENT_BINARY_DIR}/config-${name}")
endfunction()

pnqt_test(tst_textfile)
pnqt_test(tst_schemes)
pnqt_test(tst_editorcommands)
pnqt_test(tst_search)
pnqt_test(tst_mainwindow)
pnqt_test(tst_linediff)
pnqt_test(tst_filesearch)
pnqt_test(tst_filereplace)
pnqt_test(tst_diffwindow)
pnqt_test(tst_minimap)
pnqt_test(tst_tools)
pnqt_test(tst_clips)
