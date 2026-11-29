include_guard(GLOBAL)

# Install rules and CPack settings for the Windows installer and portable ZIP.
# Called by vsmm_setup_packaging(), whose scope receives the CPACK_* variables.
macro(vsmm_package_windows target)
    install(TARGETS ${target} RUNTIME DESTINATION bin)
    # Bundle runtime DLLs from vcpkg (libzip and its dependencies)
    install(FILES "$<TARGET_RUNTIME_DLLS:${target}>" DESTINATION bin)

    # NSIS for install wizard, ZIP for portable standalone package
    set(CPACK_GENERATOR "NSIS;ZIP")
    set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES64")

    set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${CPACK_PACKAGE_VERSION}-win64-installer")
    set(CPACK_ARCHIVE_FILE_NAME "${CPACK_PACKAGE_NAME}-${CPACK_PACKAGE_VERSION}-win64-portable")

    # Set image shown inside installer window
    set(CPACK_PACKAGE_ICON "${CMAKE_SOURCE_DIR}/assets/logo/VSMM_Logo.bmp")

    # Set the installer UI and paths
    set(CPACK_NSIS_PACKAGE_NAME "Vintage Story Mod Manager")
    set(CPACK_NSIS_DISPLAY_NAME "Vintage Story Mod Manager")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "Vintage Story Mod Manager")

    # Set the licence shown in the NSIS installer
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/packaging/license.txt")

    # Set installer icon
    set(CPACK_NSIS_MUI_ICON "${CMAKE_SOURCE_DIR}/assets/logo/VSMM_Logo.ico")

    # Set up the Start Menu, desktop and Control Panel entries
    set(CPACK_PACKAGE_EXECUTABLES "${target}" "Vintage Story Mod Manager")
    set(CPACK_CREATE_DESKTOP_LINKS "${target}")
    set(CPACK_NSIS_INSTALLED_ICON_NAME "bin\\\\${target}.exe")
    # Create shortcut on user desktop
    set(CPACK_NSIS_EXTRA_INSTALL_COMMANDS
            "CreateShortCut \\\"$DESKTOP\\\\Vintage Story Mod Manager.lnk\\\" \\\"$INSTDIR\\\\bin\\\\${target}.exe\\\"")
    # Delete desktop shortcut when user uninstalls program
    set(CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS
            "Delete \\\"$DESKTOP\\\\Vintage Story Mod Manager.lnk\\\"")

    # Deployment script
    qt_generate_deploy_qml_app_script(
            TARGET ${target}
            OUTPUT_SCRIPT deploy_script
            NO_UNSUPPORTED_PLATFORM_ERROR
    )
    install(SCRIPT ${deploy_script})
endmacro()
