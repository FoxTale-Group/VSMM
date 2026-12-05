include_guard(GLOBAL)

# Writes VSMM's desktop entry to PATH, shown under NAME, with any extra lines passed after it.
function(vsmm_write_desktop_entry path name)
    file(WRITE "${path}"
            "[Desktop Entry]\n"
            "Type=Application\n"
            "Name=${name}\n"
            "Comment=A custom mod manager for Vintage Story\n"
            "Exec=${CMAKE_PROJECT_NAME}\n"
            "Icon=VSMM\n"
            "Categories=Game;Utility;\n"
            "Terminal=false\n"
            ${ARGN}
    )
endfunction()

# Install rules and CPack settings for the Linux tarballs, DEB and RPM.
# Called by vsmm_setup_packaging(), whose scope receives the CPACK_* variables.
macro(vsmm_package_linux target)
    install(TARGETS ${target} RUNTIME DESTINATION bin)

    set(CPACK_GENERATOR "TXZ;TGZ;DEB;RPM")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")

    vsmm_write_desktop_entry("${CMAKE_CURRENT_BINARY_DIR}/VSMM.desktop" "${APP_DISPLAY_NAME}")

    # AppImage variant for scripts/build_appimage.py, named apart so it can't hide the native entry
    set(VSMM_APPIMAGE_DESKTOP_ID "io.github.foxtale_group.VSMM.AppImage.desktop")
    vsmm_write_desktop_entry("${CMAKE_BINARY_DIR}/appimage/${VSMM_APPIMAGE_DESKTOP_ID}"
            "${APP_DISPLAY_NAME} (AppImage)" "StartupWMClass=${CMAKE_PROJECT_NAME}\n")

    # Install .desktop file and icon
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/VSMM.desktop" DESTINATION share/applications)
    install(FILES "${CMAKE_SOURCE_DIR}/assets/logo/VSMM.png" DESTINATION share/icons/hicolor/256x256/apps)

    # AppStream metadata for software centres.
    # Read from a repo or after install, never from a downloaded .rpm/.deb.
    string(TIMESTAMP VSMM_RELEASE_DATE "%Y-%m-%d" UTC)
    set(VSMM_DESKTOP_ID "VSMM.desktop")
    configure_file("${CMAKE_SOURCE_DIR}/packaging/io.github.foxtale_group.VSMM.metainfo.xml.in"
                   "${CMAKE_CURRENT_BINARY_DIR}/io.github.foxtale_group.VSMM.metainfo.xml" @ONLY)
    set(VSMM_DESKTOP_ID "${VSMM_APPIMAGE_DESKTOP_ID}")
    configure_file("${CMAKE_SOURCE_DIR}/packaging/io.github.foxtale_group.VSMM.metainfo.xml.in"
                   "${CMAKE_BINARY_DIR}/appimage/io.github.foxtale_group.VSMM.metainfo.xml" @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/io.github.foxtale_group.VSMM.metainfo.xml" DESTINATION share/metainfo)

    # --- DEB-SPECIFIC ---
    set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "amd64")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${CPACK_PACKAGE_CONTACT}")
    set(CPACK_DEBIAN_PACKAGE_SECTION "games")
    set(CPACK_DEBIAN_PACKAGE_HOMEPAGE ${PACKAGE_HOMEPAGE})
    set(CPACK_DEBIAN_PACKAGE_DEPENDS
            "qml6-module-qtquick-dialogs,
            qml6-module-qtquick-effects,
            qml6-module-qtquick-window,
            libqt6network6,
            libqt6sql6-sqlite,
            qt6-qpa-plugins,
            libzip5"
    )
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)  # Detect library dependencies automatically

    # Install DEB package license file, with the font licenses appended
    file(READ "${CMAKE_SOURCE_DIR}/packaging/license.txt" _vsmm_copyright)
    foreach (_font_license IN LISTS VSMM_FONT_LICENSES)
        file(READ "${_font_license}" _font_license_text)
        string(APPEND _vsmm_copyright "\n\n--- Bundled font ---\n\n${_font_license_text}")
    endforeach ()
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/copyright" "${_vsmm_copyright}")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/copyright" DESTINATION "share/doc/${CPACK_PACKAGE_NAME}")

    # --- RPM-SPECIFIC ---
    set(CPACK_RPM_PACKAGE_ARCHITECTURE "x86_64")
    set(CPACK_RPM_PACKAGE_URL ${PACKAGE_HOMEPAGE})
    set(CPACK_RPM_PACKAGE_VENDOR "${CPACK_PACKAGE_VENDOR}")

    # Ship the licence texts, as distro policy expects. `rpm -qL` reads them.
    # Arch and the AppImage also take them from here.
    install(FILES "${CMAKE_SOURCE_DIR}/packaging/license.txt" ${VSMM_FONT_LICENSES}
            DESTINATION "share/licenses/${CPACK_PACKAGE_NAME}")
    set(CPACK_RPM_USER_FILELIST "%license /usr/share/licenses/${CPACK_PACKAGE_NAME}/license.txt")
    foreach (_font_license IN LISTS VSMM_FONT_LICENSES)
        cmake_path(GET _font_license FILENAME _font_license_name)
        list(APPEND CPACK_RPM_USER_FILELIST "%license /usr/share/licenses/${CPACK_PACKAGE_NAME}/${_font_license_name}")
    endforeach ()

    # Require libQt6Svg by soname, so SVGs display on any RPM distribution
    set(CPACK_RPM_PACKAGE_REQUIRES "libQt6Svg.so.6()(64bit)")
    set(CPACK_RPM_PACKAGE_AUTOREQPROV "yes") # Detect library dependencies automatically
    set(CPACK_RPM_PACKAGE_LICENSE "GPL-3.0-or-later AND OFL-1.1")

    # Keep the bundled libvsmm-* libraries out of the automatic Provides/Requires
    set(CPACK_RPM_SPEC_MORE_DEFINE [=[
        %global __provides_exclude_from ^/usr/lib/vsmm/.*$
        %global __requires_exclude ^libvsmm-.*\.so.*$
        ]=])

    set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
            "/usr/share/applications"
            "/usr/share/icons"
            "/usr/share/icons/hicolor"
            "/usr/share/icons/hicolor/256x256"
            "/usr/share/icons/hicolor/256x256/apps"
            "/usr/share/doc"
            "/usr/share/licenses"
            "/usr/share/metainfo")

    # Version formatting for both DEB and RPM
    string(REPLACE "-" "~" DISTRO_VER "${VSMM_RELEASE_VERSION}")
    set(CPACK_DEBIAN_PACKAGE_VERSION "${DISTRO_VER}")
    set(CPACK_RPM_PACKAGE_VERSION "${DISTRO_VER}")
endmacro()
