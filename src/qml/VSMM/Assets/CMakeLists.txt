# Packaging installs the logo from assets/logo/.
set(logo ${CMAKE_SOURCE_DIR}/assets/logo/VSMM.png)
set_source_files_properties(${logo} PROPERTIES QT_RESOURCE_ALIAS logo/VSMM.png)
vsmm_add_qml_module(VSMM_Assets VSMM.Assets RESOURCES ${logo})
