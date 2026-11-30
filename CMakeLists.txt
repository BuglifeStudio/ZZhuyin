cmake_minimum_required(VERSION 3.20)

if(CMAKE_HOST_APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS target architectures")
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment version")
    endif()
endif()

project(ZZhuyin VERSION 0.2.0 LANGUAGES CXX)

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
)

target_link_libraries(zzhuyin_shared PUBLIC zzhuyin_core)

if(MSVC)
    target_compile_options(zzhuyin_shared PRIVATE /W4 /utf-8 /permissive-)
else()
    target_compile_options(zzhuyin_shared PRIVATE -Wall -Wextra -Wpedantic)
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
        uuid
    )
    target_compile_definitions(zzhuyin_tsf PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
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
    tests/test_mac_keymap.cpp
)

target_compile_definitions(zzhuyin_tests PRIVATE
    ZZHUYIN_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)

if(APPLE)
    target_sources(zzhuyin_tests PRIVATE tests/test_macos_bridge.mm)
    target_link_libraries(zzhuyin_tests PRIVATE zzhuyin_macos_bridge)
    set_source_files_properties(
        tests/test_macos_bridge.mm
        PROPERTIES COMPILE_OPTIONS "-fobjc-arc"
    )
else()
    target_sources(zzhuyin_tests PRIVATE src/macos/MacKeyMap.cpp)
    target_link_libraries(zzhuyin_tests PRIVATE zzhuyin_core zzhuyin_shared)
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
