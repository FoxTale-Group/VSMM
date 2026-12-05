include_guard(GLOBAL)

include("${CMAKE_CURRENT_LIST_DIR}/Linux.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Windows.cmake")

# Sets up install rules and CPack packages for TARGET.
# CPack reads the CPACK_* variables from the scope of include(CPack).
# The platform parts are macros, so their set() calls stay in this function's scope.
function(vsmm_setup_packaging)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "TARGET" "")
    if (NOT arg_TARGET)
        message(FATAL_ERROR "vsmm_setup_packaging: TARGET is required")
    endif ()

    # PACKAGE METADATA
    set(CPACK_PACKAGE_NAME "vintagestory-mod-manager")
    set(CPACK_PACKAGE_VERSION "${VSMM_RELEASE_VERSION}")
    set(CPACK_PACKAGE_VENDOR "FoxTale Group - VSMM Team")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Mod manager for Vintage Story")
    set(CPACK_PACKAGE_DESCRIPTION_FILE "${CMAKE_SOURCE_DIR}/packaging/package_description")
    file(READ "${CMAKE_SOURCE_DIR}/packaging/package_description" CPACK_PACKAGE_DESCRIPTION)
    set(CPACK_PACKAGE_CONTACT "FoxTale Group <contact@foxtale.org>")
    set(PACKAGE_HOMEPAGE "https://github.com/FoxTale-Group/VSMM")

    # OFL texts of the fonts compiled into the app. OFL-1.1 requires one beside every copy.
    set(VSMM_FONT_LICENSES
            "${CMAKE_SOURCE_DIR}/src/qml/VSMM/Assets/fonts/Nunito-OFL.txt"
            "${CMAKE_SOURCE_DIR}/src/qml/VSMM/Assets/fonts/Lora-OFL.txt")

    # CPACK CONFIGURATION
    set(CPACK_PACKAGE_DIRECTORY "${PROJECT_BINARY_DIR}/pkg")
    set(CPACK_THREADS 6)
    set(CPACK_COMPRESSION_LEVEL 9)
    set(CPACK_SOURCE_GENERATOR "TGZ;ZIP")

    if (UNIX AND NOT APPLE)
        vsmm_package_linux(${arg_TARGET})
    elseif (WIN32)
        vsmm_package_windows(${arg_TARGET})
    endif ()

    include(CPack)
endfunction()
