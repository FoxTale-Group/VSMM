# Setup Qt Policies
qt_policy(SET QTP0001 NEW) # Set default path to qrc:/qt/qml
qt_policy(SET QTP0004 NEW) # Generates separate qml dirs for each module
qt_policy(SET QTP0005 NEW) # QML Module IMPORTS can use CMake target names

configure_file(constants.hpp.in constants.hpp)

# Set unified target directory for sub-libs generated qmldir and .qmltypes
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml_imports)

# Rebuilt each configure, never list(APPEND): that reads back the FORCE-cached value and
# grows the list by a duplicate every time. STRING not PATH, it is a ";"-separated list.
set(QML_IMPORT_PATH
        "${QT_QML_OUTPUT_DIRECTORY}"
        CACHE STRING "Qt Creator QML Import Paths" FORCE)

# Prefix lets the RPM filter our libs out of Provides/Requires by pattern, so a new one is
# covered automatically. Directory-scoped: reaches every lib below, nothing outside src/.
set(CMAKE_SHARED_LIBRARY_PREFIX "libvsmm-")

# Add libs and qml modules subdirectories
add_subdirectory(interfaces Interfaces)
add_subdirectory(httpclient)
add_subdirectory(config Config)
add_subdirectory(zip)
add_subdirectory(modentry)
add_subdirectory(modstore ModStore)
add_subdirectory(imgprovider)
add_subdirectory(modlistmodel ModListModel)
add_subdirectory(modloader ModLoader)
add_subdirectory(modsortfiltermodel ModSortFilterModel)
add_subdirectory(modupdatemodel ModUpdateModel)
add_subdirectory(gamemngr GameMngr)
add_subdirectory(modinfocache ModInfoCache)
add_subdirectory(qml)

if (BUILD_TESTING)
    add_subdirectory(tests)
endif ()

# Set main app executable sources
if (UNIX AND NOT APPLE)
    set(EXECUTABLES main.cpp App.cpp)
    qt_add_executable(${PROJECT_NAME} ${EXECUTABLES})
elseif (WIN32)
    set(EXECUTABLES main.cpp App.cpp app.rc)
    qt_add_executable(${PROJECT_NAME} WIN32 ${EXECUTABLES})
endif ()


# Set and add project dependencies & link target libraries
set(PROJECT_DEPENDENCIES_AND_LIBRARIES
        Config
        ZipArchive
        ModStore
        ImgProvider
        ModListModel
        ModLoader
        ModSortFilterModel
        ModUpdateModel
        HttpClient
        GameMngr
        ModInfoCache)
add_dependencies(${PROJECT_NAME} ${PROJECT_DEPENDENCIES_AND_LIBRARIES})
get_property(VSMM_QML_MODULES GLOBAL PROPERTY VSMM_QML_MODULES)
target_link_libraries(${PROJECT_NAME} PRIVATE ${PROJECT_DEPENDENCIES_AND_LIBRARIES} ${VSMM_QML_MODULES} Qt6::QuickControls2)

# Include target dir
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

# Top-level files only, qml/VSMM/ holds the other modules
file(GLOB QML_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS "qml/*.qml")

qt_add_qml_module(${PROJECT_NAME}
        URI VSMM.App
        VERSION 1.0
        QML_FILES ${QML_FILES}
        IMPORTS
            VSMM.Config
            VSMM.ModStore
            VSMM.ModListModel
            VSMM.ModLoader
            VSMM.ModSortFilterModel
            VSMM.ModUpdateModel
            VSMM.GameMngr)

# Bytecode only, no AOT: AOT output links Qt_6_PRIVATE_API, which distros do not advertise,
# so rpm generates a dependency nothing can satisfy.
set_target_properties(${PROJECT_NAME} PROPERTIES QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")

# Install rules and CPack packages
include("${CMAKE_SOURCE_DIR}/packaging/Packaging.cmake")
vsmm_setup_packaging(TARGET ${PROJECT_NAME})
