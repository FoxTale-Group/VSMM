# Adds the QML module in this folder: .qml/.js files as QML, .svg/.png files as resources.
# --only-bytecode keeps Qt private API symbols out of the rpm dependencies.
function(vsmm_add_qml_module target uri)
    cmake_parse_arguments(PARSE_ARGV 2 ARG "" "" "SINGLETONS;RESOURCES")

    file(GLOB_RECURSE files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS "*.qml" "*.js")
    file(GLOB_RECURSE resources RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS "*.svg" "*.png" "*.ttf")
    foreach (singleton IN LISTS ARG_SINGLETONS)
        set_source_files_properties(${singleton} PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
    endforeach ()

    qt_add_qml_module(${target}
            URI ${uri}
            VERSION 1.0
            STATIC
            QML_FILES ${files}
            RESOURCES ${resources} ${ARG_RESOURCES})
    set_target_properties(${target} PROPERTIES QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")

    # Static plugins initialise only when linked (App.cpp loads VSMM.Style by name).
    set_property(GLOBAL APPEND PROPERTY VSMM_QML_MODULES ${target} ${target}plugin)
endfunction()

add_subdirectory(VSMM/Assets)
add_subdirectory(VSMM/Theme)
add_subdirectory(VSMM/Style)
add_subdirectory(VSMM/UIComponents)
add_subdirectory(VSMM/ModList)
add_subdirectory(VSMM/MainView)
add_subdirectory(VSMM/Settings)
