include_guard(GLOBAL)

# Install rules and CPack settings for the Windows installer and portable ZIP.
# Called by vsmm_setup_packaging(), whose scope receives the CPACK_* variables.
macro(vsmm_package_windows target)
    install(TARGETS ${target} RUNTIME DESTINATION bin)
    # Bundle runtime DLLs from vcpkg (libzip and its dependencies)
    install(FILES "$<TARGET_RUNTIME_DLLS:${target}>" DESTINATION bin)
    install(FILES "${CMAKE_SOURCE_DIR}/packaging/license.txt" ${VSMM_FONT_LICENSES} DESTINATION licenses)

    # Inno Setup for the install wizard, ZIP for the portable package
    set(CPACK_GENERATOR "INNOSETUP;ZIP")

    set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${CPACK_PACKAGE_VERSION}-win64-installer")
    set(CPACK_ARCHIVE_FILE_NAME "${CPACK_PACKAGE_NAME}-${CPACK_PACKAGE_VERSION}-win64-portable")

    # Identifies the app across upgrades. Never change it.
    # Same id as the AppStream metainfo.
    set(CPACK_INNOSETUP_SETUP_AppId "io.github.foxtale_group.VSMM")
    set(CPACK_INNOSETUP_SETUP_AppName "Vintage Story Mod Manager")
    set(CPACK_INNOSETUP_SETUP_UninstallDisplayName "Vintage Story Mod Manager")
    # Backslashes are doubled again because CPackConfig.cmake stores them unescaped
    set(CPACK_INNOSETUP_SETUP_UninstallDisplayIcon "{app}\\\\bin\\\\${target}.exe")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "Vintage Story Mod Manager")
    set(CPACK_INNOSETUP_PROGRAM_MENU_FOLDER "Vintage Story Mod Manager")

    # 64-bit only, in 64-bit mode on x64 and on Arm64 through emulation
    set(CPACK_INNOSETUP_ARCHITECTURE "x64")
    set(CPACK_INNOSETUP_SETUP_ArchitecturesAllowed "x64compatible")
    set(CPACK_INNOSETUP_SETUP_ArchitecturesInstallIn64BitMode "x64compatible")

    # Wizard look: icon, small header image and licence page.
    # "dynamic" follows the Windows light or dark mode.
    set(CPACK_INNOSETUP_USE_MODERN_WIZARD ON)
    set(CPACK_INNOSETUP_SETUP_WizardStyle "modern dynamic")
    set(CPACK_INNOSETUP_ICON_FILE "${CMAKE_SOURCE_DIR}/assets/logo/VSMM_Logo.ico")
    set(CPACK_PACKAGE_ICON "${CMAKE_SOURCE_DIR}/assets/logo/VSMM_Logo.bmp")
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/packaging/license.txt")

    # Start Menu entry, optional desktop shortcut and "Launch" checkbox on the last page
    set(CPACK_PACKAGE_EXECUTABLES "${target}" "Vintage Story Mod Manager")
    set(CPACK_CREATE_DESKTOP_LINKS "${target}")
    set(CPACK_INNOSETUP_RUN_EXECUTABLES "${target}")

    # Deployment script
    qt_generate_deploy_qml_app_script(
            TARGET ${target}
            OUTPUT_SCRIPT deploy_script
            NO_UNSUPPORTED_PLATFORM_ERROR
    )
    install(SCRIPT ${deploy_script})
endmacro()
