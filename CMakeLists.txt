cmake_minimum_required(VERSION 3.20)

if(CMAKE_HOST_APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS target architectures")
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment version")
    endif()
endif()

project(ZZhuyin VERSION 0.3.8 LANGUAGES CXX)

if(MSVC)
    # Statically link MSVC runtime (/MT in Release, /MTd in Debug) so zzhuyin_tsf.dll
    # has zero external dependency on MSVCP140.dll / VCRUNTIME140.dll across all Windows PCs.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(zzhuyin_core STATIC
    src/core/key_mapper.cpp
    src/core/composer.cpp
    src/core/imechlex_dict.cpp
    src/core/zdict.cpp
    src/core/candidate.cpp
    src/core/engine.cpp
)

target_include_directories(zzhuyin_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(MSVC)
    target_compile_options(zzhuyin_core PRIVATE /W4 /utf-8 /permissive-)
else()
    target_compile_options(zzhuyin_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(zzhuyin_shared STATIC
    src/shared/config_yaml.cpp
    src/shared/update_checker.cpp
)

target_link_libraries(zzhuyin_shared PUBLIC zzhuyin_core)

if(MSVC)
    target_compile_options(zzhuyin_shared PRIVATE /W4 /utf-8 /permissive-)
else()
    target_compile_options(zzhuyin_shared PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(zzhuyin_linux_common STATIC
    src/linux/LinuxKeyMap.cpp
    src/linux/LinuxUtf8.cpp
    src/linux/LinuxPaths.cpp
    src/linux/LinuxConfigStore.cpp
    src/linux/LinuxTextConverter.cpp
    src/linux/LinuxEngineSession.cpp
    src/linux/LinuxPanelState.cpp
    src/linux/LinuxIpc.cpp
    src/linux/LinuxUiModels.cpp
    src/linux/LinuxUpdateState.cpp
)

target_link_libraries(zzhuyin_linux_common PUBLIC zzhuyin_core zzhuyin_shared)

if(MSVC)
    target_compile_options(zzhuyin_linux_common PRIVATE /W4 /utf-8 /permissive-)
else()
    target_compile_options(zzhuyin_linux_common PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UNIX AND NOT APPLE)
    include(GNUInstallDirs)

    option(ZZHUYIN_BUILD_IBUS "Build Linux IBus engine" ON)
    option(ZZHUYIN_BUILD_GTK_UI "Build Linux GTK4 setup & symbol UI" ON)
    option(ZZHUYIN_USE_OPENCC "Use OpenCC for Traditional-to-Simplified conversion on Linux" ON)

    target_compile_definitions(zzhuyin_linux_common PUBLIC
        ZZHUYIN_LINUX_DATADIR="${CMAKE_INSTALL_FULL_DATADIR}"
    )

    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_FOUND)
        set(ZZHUYIN_LINUX_ICONS_DIR "${CMAKE_CURRENT_BINARY_DIR}/linux_icons")
        set(ZZHUYIN_LINUX_ICON_STAMP "${ZZHUYIN_LINUX_ICONS_DIR}/hicolor/scalable/apps/zzhuyin.svg")
        add_custom_command(
            OUTPUT "${ZZHUYIN_LINUX_ICON_STAMP}"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_linux_icons.py"
                --ico "${CMAKE_CURRENT_SOURCE_DIR}/src/tsf/zzhuyin.ico"
                --out-dir "${ZZHUYIN_LINUX_ICONS_DIR}"
            DEPENDS
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_linux_icons.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/src/tsf/zzhuyin.ico"
            COMMENT "Generating Linux Freedesktop hicolor icons"
            VERBATIM
        )
        add_custom_target(zzhuyin_linux_icons ALL DEPENDS "${ZZHUYIN_LINUX_ICON_STAMP}")
    endif()

    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(IBUS QUIET ibus-1.0 glib-2.0 gio-2.0 gio-unix-2.0)
        pkg_check_modules(GTK4 QUIET gtk4)
        pkg_check_modules(GTK4_LAYER_SHELL QUIET gtk4-layer-shell-0)
        pkg_check_modules(OPENCC QUIET opencc)
        pkg_check_modules(ICU QUIET icu-i18n icu-uc)
        pkg_check_modules(CANBERRA QUIET libcanberra)
        message(STATUS "Linux deps probe: ibus-1.0=${IBUS_FOUND}, gtk4=${GTK4_FOUND}, gtk4-layer-shell=${GTK4_LAYER_SHELL_FOUND}, opencc=${OPENCC_FOUND}, icu=${ICU_FOUND}, libcanberra=${CANBERRA_FOUND}")

        if(ZZHUYIN_USE_OPENCC AND OPENCC_FOUND)
            target_compile_definitions(zzhuyin_linux_common PRIVATE ZZHUYIN_HAS_OPENCC=1)
            target_include_directories(zzhuyin_linux_common PRIVATE ${OPENCC_INCLUDE_DIRS})
            target_link_directories(zzhuyin_linux_common PUBLIC ${OPENCC_LIBRARY_DIRS})
            target_link_libraries(zzhuyin_linux_common PUBLIC ${OPENCC_LIBRARIES})
        elseif(ICU_FOUND)
            target_compile_definitions(zzhuyin_linux_common PRIVATE ZZHUYIN_HAS_ICU=1)
            target_include_directories(zzhuyin_linux_common PRIVATE ${ICU_INCLUDE_DIRS})
            target_link_directories(zzhuyin_linux_common PUBLIC ${ICU_LIBRARY_DIRS})
            target_link_libraries(zzhuyin_linux_common PUBLIC ${ICU_LIBRARIES})
        endif()

        if(ZZHUYIN_BUILD_IBUS)
            if(IBUS_FOUND)
                set(ZZHUYIN_IBUS_ENGINE_EXEC "${CMAKE_INSTALL_FULL_LIBEXECDIR}/ibus-engine-zzhuyin")
                set(ZZHUYIN_IBUS_SETUP_EXEC "${CMAKE_INSTALL_FULL_BINDIR}/ibus-setup-zzhuyin")
                set(ZZHUYIN_IBUS_SYMBOL_UI_EXEC "${CMAKE_INSTALL_FULL_LIBEXECDIR}/ibus-zzhuyin-symbol-ui")
                set(ZZHUYIN_IBUS_ICON "zzhuyin")

                configure_file(
                    "${CMAKE_CURRENT_SOURCE_DIR}/src/linux/zzhuyin.xml.in"
                    "${CMAKE_CURRENT_BINARY_DIR}/zzhuyin.xml"
                    @ONLY
                )

                add_executable(ibus-engine-zzhuyin
                    src/linux/main.cpp
                    src/linux/ZZhuyinIBusEngine.cpp
                    src/linux/LinuxUpdateChecker.cpp
                )
                target_compile_definitions(ibus-engine-zzhuyin PRIVATE
                    ZZHUYIN_VERSION_STRING="${PROJECT_VERSION}"
                    ZZHUYIN_IBUS_SETUP_EXEC="${ZZHUYIN_IBUS_SETUP_EXEC}"
                    ZZHUYIN_IBUS_SYMBOL_UI_EXEC="${ZZHUYIN_IBUS_SYMBOL_UI_EXEC}"
                )
                target_include_directories(ibus-engine-zzhuyin PRIVATE
                    ${IBUS_INCLUDE_DIRS}
                )
                target_link_directories(ibus-engine-zzhuyin PRIVATE
                    ${IBUS_LIBRARY_DIRS}
                )
                target_link_libraries(ibus-engine-zzhuyin PRIVATE
                    zzhuyin_linux_common
                    ${IBUS_LIBRARIES}
                )
                if(CANBERRA_FOUND)
                    target_compile_definitions(ibus-engine-zzhuyin PRIVATE ZZHUYIN_HAS_CANBERRA=1)
                    target_include_directories(ibus-engine-zzhuyin PRIVATE ${CANBERRA_INCLUDE_DIRS})
                    target_link_directories(ibus-engine-zzhuyin PRIVATE ${CANBERRA_LIBRARY_DIRS})
                    target_link_libraries(ibus-engine-zzhuyin PRIVATE ${CANBERRA_LIBRARIES})
                endif()
                target_compile_options(ibus-engine-zzhuyin PRIVATE -Wall -Wextra)
            else()
                message(STATUS "ibus-1.0 not found; skipping ibus-engine-zzhuyin target.")
            endif()
        endif()

        if(ZZHUYIN_BUILD_GTK_UI)
            if(GTK4_FOUND)
                add_executable(ibus-setup-zzhuyin
                    src/linux/setup/main.cpp
                    src/linux/LinuxUpdateChecker.cpp
                )
                target_compile_definitions(ibus-setup-zzhuyin PRIVATE
                    ZZHUYIN_VERSION_STRING="${PROJECT_VERSION}"
                )
                target_include_directories(ibus-setup-zzhuyin PRIVATE
                    ${GTK4_INCLUDE_DIRS}
                )
                target_link_directories(ibus-setup-zzhuyin PRIVATE
                    ${GTK4_LIBRARY_DIRS}
                )
                target_link_libraries(ibus-setup-zzhuyin PRIVATE
                    zzhuyin_linux_common
                    ${GTK4_LIBRARIES}
                )
                target_compile_options(ibus-setup-zzhuyin PRIVATE -Wall -Wextra)

                add_executable(ibus-zzhuyin-symbol-ui
                    src/linux/symbol_ui/main.cpp
                )
                target_include_directories(ibus-zzhuyin-symbol-ui PRIVATE
                    ${GTK4_INCLUDE_DIRS}
                )
                target_link_directories(ibus-zzhuyin-symbol-ui PRIVATE
                    ${GTK4_LIBRARY_DIRS}
                )
                target_link_libraries(ibus-zzhuyin-symbol-ui PRIVATE
                    zzhuyin_linux_common
                    ${GTK4_LIBRARIES}
                )
                if(GTK4_LAYER_SHELL_FOUND)
                    target_compile_definitions(ibus-zzhuyin-symbol-ui PRIVATE ZZHUYIN_HAS_GTK4_LAYER_SHELL=1)
                    target_include_directories(ibus-zzhuyin-symbol-ui PRIVATE ${GTK4_LAYER_SHELL_INCLUDE_DIRS})
                    target_link_directories(ibus-zzhuyin-symbol-ui PRIVATE ${GTK4_LAYER_SHELL_LIBRARY_DIRS})
                    target_link_libraries(ibus-zzhuyin-symbol-ui PRIVATE ${GTK4_LAYER_SHELL_LIBRARIES})
                endif()
                target_compile_options(ibus-zzhuyin-symbol-ui PRIVATE -Wall -Wextra)
            else()
                message(STATUS "gtk4 not found; skipping ibus-setup-zzhuyin and ibus-zzhuyin-symbol-ui targets.")
            endif()
        endif()
    endif()

    set(ZZHUYIN_ZDICT_PATH "" CACHE FILEPATH "Optional path to zzhuyin.zdict to install for Linux IBus")
    if(NOT ZZHUYIN_ZDICT_PATH AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/dist/zzhuyin.zdict")
        set(ZZHUYIN_ZDICT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/dist/zzhuyin.zdict")
    endif()

    if(TARGET ibus-engine-zzhuyin)
        install(TARGETS ibus-engine-zzhuyin
            RUNTIME DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}"
        )
        install(FILES "${CMAKE_CURRENT_BINARY_DIR}/zzhuyin.xml"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/ibus/component"
        )
    endif()

    if(TARGET ibus-setup-zzhuyin)
        install(TARGETS ibus-setup-zzhuyin
            RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        )
    endif()

    if(TARGET ibus-zzhuyin-symbol-ui)
        install(TARGETS ibus-zzhuyin-symbol-ui
            RUNTIME DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}"
        )
    endif()

    if(Python3_FOUND)
        install(DIRECTORY "${ZZHUYIN_LINUX_ICONS_DIR}/hicolor"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons"
        )
    endif()

    if(ZZHUYIN_ZDICT_PATH AND EXISTS "${ZZHUYIN_ZDICT_PATH}")
        install(FILES "${ZZHUYIN_ZDICT_PATH}"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/zzhuyin"
            RENAME "zzhuyin.zdict"
        )
    else()
        message(STATUS "ZZHUYIN_ZDICT_PATH not provided; Linux package will look for dictionary in ~/.local/share/zzhuyin/ or /usr/share/zzhuyin/.")
    endif()

    set(CPACK_PACKAGE_NAME "ibus-zzhuyin")
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(CPACK_PACKAGE_VENDOR "ZZhuyin Contributors")
    set(CPACK_PACKAGE_CONTACT "https://github.com/zack709/ZZhuyin")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Traditional Windows 7 style Zhuyin (Bopomofo) input method for IBus")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")

    set(CPACK_DEBIAN_PACKAGE_NAME "ibus-zzhuyin")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "ibus")
    set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
    set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
        "${CMAKE_CURRENT_SOURCE_DIR}/installer/linux/postinst;${CMAKE_CURRENT_SOURCE_DIR}/installer/linux/postrm"
    )

    set(CPACK_RPM_PACKAGE_NAME "ibus-zzhuyin")
    set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
    set(CPACK_RPM_PACKAGE_LICENSE "Apache-2.0 WITH Commons-Clause")
    set(CPACK_RPM_PACKAGE_GROUP "System Environment/Libraries")
    set(CPACK_RPM_PACKAGE_REQUIRES "ibus")
    set(CPACK_RPM_POST_INSTALL_SCRIPT_FILE "${CMAKE_CURRENT_SOURCE_DIR}/installer/linux/postinst")
    set(CPACK_RPM_POST_UNINSTALL_SCRIPT_FILE "${CMAKE_CURRENT_SOURCE_DIR}/installer/linux/postrm")
    set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
        "/usr/share/ibus"
        "/usr/share/ibus/component"
        "/usr/share/icons"
        "/usr/share/icons/hicolor"
        "/usr/share/icons/hicolor/scalable"
        "/usr/share/icons/hicolor/scalable/apps"
        "/usr/share/icons/hicolor/scalable/status"
    )

    include(CPack)
endif()

if(APPLE)
    enable_language(OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 20)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
    set(CMAKE_OBJCXX_EXTENSIONS OFF)

    add_library(zzhuyin_macos_bridge STATIC
        src/macos/MacKeyMap.cpp
        src/macos/MacConfigStore.mm
        src/macos/MacBridge.mm
        src/macos/MacCandidatePanel.mm
        src/macos/MacSymbolPanel.mm
        src/macos/MacModeIcon.mm
        src/macos/MacSettingsWindow.mm
        src/macos/MacUpdateChecker.mm
    )
    target_compile_definitions(zzhuyin_macos_bridge PRIVATE
        ZZHUYIN_VERSION_STRING="${PROJECT_VERSION}"
    )
    target_link_libraries(zzhuyin_macos_bridge PUBLIC
        zzhuyin_core
        zzhuyin_shared
        "-framework Foundation"
        "-framework AppKit"
        "-framework UniformTypeIdentifiers"
    )
    target_compile_options(zzhuyin_macos_bridge PRIVATE -Wall -Wextra -Wpedantic)
    set_source_files_properties(
        src/macos/MacConfigStore.mm
        src/macos/MacBridge.mm
        src/macos/MacCandidatePanel.mm
        src/macos/MacSymbolPanel.mm
        src/macos/MacModeIcon.mm
        src/macos/MacSettingsWindow.mm
        src/macos/MacUpdateChecker.mm
        PROPERTIES COMPILE_OPTIONS "-fobjc-arc"
    )

    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    set(ZZHUYIN_MACOS_RES_DIR "${CMAKE_CURRENT_BINARY_DIR}/macos_resources")
    set(ZZHUYIN_MACOS_ICNS "${ZZHUYIN_MACOS_RES_DIR}/zzhuyin.icns")
    set(ZZHUYIN_MACOS_MENU_TIFF "${ZZHUYIN_MACOS_RES_DIR}/zzhuyin_menu.tiff")
    set(ZZHUYIN_MACOS_MENU_SIMP_TIFF "${ZZHUYIN_MACOS_RES_DIR}/zzhuyin_menu_simp.tiff")
    add_custom_command(
        OUTPUT "${ZZHUYIN_MACOS_ICNS}" "${ZZHUYIN_MACOS_MENU_TIFF}" "${ZZHUYIN_MACOS_MENU_SIMP_TIFF}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_macos_icons.py"
            --ico "${CMAKE_CURRENT_SOURCE_DIR}/src/tsf/zzhuyin.ico"
            --out-dir "${ZZHUYIN_MACOS_RES_DIR}"
        DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_macos_icons.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/tsf/zzhuyin.ico"
        COMMENT "Generating macOS .icns and HiDPI menu bar icons"
        VERBATIM
    )
    set_source_files_properties(
        "${ZZHUYIN_MACOS_ICNS}"
        "${ZZHUYIN_MACOS_MENU_TIFF}"
        "${ZZHUYIN_MACOS_MENU_SIMP_TIFF}"
        PROPERTIES GENERATED TRUE MACOSX_PACKAGE_LOCATION "Resources"
    )
    set_source_files_properties(
        src/macos/Resources/zh_TW.lproj/InfoPlist.strings
        PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/zh_TW.lproj"
    )
    set_source_files_properties(
        src/macos/Resources/en.lproj/InfoPlist.strings
        PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/en.lproj"
    )

    add_executable(ZZhuyin MACOSX_BUNDLE
        src/macos/main.mm
        src/macos/ZZhuyinInputController.mm
        "${ZZHUYIN_MACOS_ICNS}"
        "${ZZHUYIN_MACOS_MENU_TIFF}"
        "${ZZHUYIN_MACOS_MENU_SIMP_TIFF}"
        src/macos/Resources/zh_TW.lproj/InfoPlist.strings
        src/macos/Resources/en.lproj/InfoPlist.strings
    )
    target_link_libraries(ZZhuyin PRIVATE
        zzhuyin_macos_bridge
        "-framework Cocoa"
        "-framework InputMethodKit"
        "-framework Carbon"
    )
    target_compile_options(ZZhuyin PRIVATE -Wall -Wextra -Wpedantic)
    set_source_files_properties(
        src/macos/main.mm
        src/macos/ZZhuyinInputController.mm
        PROPERTIES COMPILE_OPTIONS "-fobjc-arc"
    )
    set_target_properties(ZZhuyin PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/src/macos/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.buglife.inputmethod.ZZhuyin"
        MACOSX_BUNDLE_BUNDLE_NAME "ZZhuyin"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    )

    set(ZZHUYIN_ZDICT_PATH "" CACHE FILEPATH "Optional path to zzhuyin.zdict to embed in ZZhuyin.app")
    if(NOT ZZHUYIN_ZDICT_PATH AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/dist/zzhuyin.zdict")
        set(ZZHUYIN_ZDICT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/dist/zzhuyin.zdict")
    endif()
    if(ZZHUYIN_ZDICT_PATH AND EXISTS "${ZZHUYIN_ZDICT_PATH}")
        add_custom_command(TARGET ZZhuyin POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${ZZHUYIN_ZDICT_PATH}"
                "$<TARGET_BUNDLE_CONTENT_DIR:ZZhuyin>/Resources/zzhuyin.zdict"
            COMMENT "Embedding zzhuyin.zdict into ZZhuyin.app/Contents/Resources/"
            VERBATIM
        )
    else()
        message(STATUS "ZZHUYIN_ZDICT_PATH not provided; ZZhuyin.app will look for user dictionary in ~/Library/Application Support/ZZhuyin/ at runtime.")
    endif()
endif()

if(WIN32)
    add_library(zzhuyin_tsf SHARED
        src/tsf/dll_main.cpp
        src/tsf/text_service.cpp
        src/tsf/display_attr.cpp
        src/tsf/candidate_wnd.cpp
        src/tsf/symbol_wnd.cpp
        src/tsf/lang_bar.cpp
        src/tsf/config_reg.cpp
        src/tsf/settings_dlg.cpp
        src/tsf/tsf_debug_log.cpp
        src/tsf/ui_element.cpp
        src/tsf/update_checker_win.cpp
        src/tsf/zzhuyin_tsf.def
        src/tsf/zzhuyin_tsf.rc
    )
    target_link_libraries(zzhuyin_tsf PRIVATE
        zzhuyin_core
        zzhuyin_shared
        comctl32
        comdlg32
        ole32
        oleaut32
        advapi32
        user32
        gdi32
        shell32
        winhttp
        uuid
    )
    target_compile_definitions(zzhuyin_tsf PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        ZZHUYIN_VERSION_STRING="${PROJECT_VERSION}"
    )
    if(MSVC)
        target_compile_options(zzhuyin_tsf PRIVATE /W4 /utf-8 /permissive-)
    endif()
endif()

enable_testing()

add_executable(zzhuyin_tests
    tests/test_main.cpp
    tests/test_dictionary.cpp
    tests/test_zdict.cpp
    tests/test_composer.cpp
    tests/test_candidate.cpp
    tests/test_engine_e2e.cpp
    tests/test_config_yaml.cpp
    tests/test_update_checker.cpp
    tests/test_mac_keymap.cpp
    tests/test_linux_keymap.cpp
    tests/test_linux_utf8.cpp
    tests/test_linux_paths_config.cpp
    tests/test_linux_engine_session.cpp
    tests/test_linux_panel_ipc.cpp
    tests/test_linux_ui_models.cpp
)

target_compile_definitions(zzhuyin_tests PRIVATE
    ZZHUYIN_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)

if(APPLE)
    target_sources(zzhuyin_tests PRIVATE tests/test_macos_bridge.mm)
    target_link_libraries(zzhuyin_tests PRIVATE zzhuyin_macos_bridge zzhuyin_linux_common)
    set_source_files_properties(
        tests/test_macos_bridge.mm
        PROPERTIES COMPILE_OPTIONS "-fobjc-arc"
    )
else()
    target_sources(zzhuyin_tests PRIVATE src/macos/MacKeyMap.cpp)
    target_link_libraries(zzhuyin_tests PRIVATE zzhuyin_core zzhuyin_shared zzhuyin_linux_common)
endif()

if(MSVC)
    target_compile_options(zzhuyin_tests PRIVATE /W4 /utf-8 /permissive-)
else()
    target_compile_options(zzhuyin_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME zzhuyin_core_tests COMMAND zzhuyin_tests)

if(WIN32)
    add_executable(zzhuyin_tsf_smoke
        tests/test_tsf_smoke.cpp
        src/tsf/config_reg.cpp
    )
    target_include_directories(zzhuyin_tsf_smoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(zzhuyin_tsf_smoke PRIVATE zzhuyin_shared ole32 advapi32 uuid)
    target_compile_definitions(zzhuyin_tsf_smoke PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    )
    if(MSVC)
        target_compile_options(zzhuyin_tsf_smoke PRIVATE /W4 /utf-8 /permissive-)
    endif()
    add_dependencies(zzhuyin_tsf_smoke zzhuyin_tsf)
    add_test(NAME zzhuyin_tsf_smoke_test COMMAND zzhuyin_tsf_smoke)
endif()
