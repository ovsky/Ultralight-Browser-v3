cmake_minimum_required(VERSION 3.16)

if(APPLE)
    project(UltralightBrowser VERSION 3.0.2 LANGUAGES CXX OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 20)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
else()
    project(UltralightBrowser VERSION 3.0.2 LANGUAGES CXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CREATE_INSTALLER "Create a Windows installer via CPack (NSIS)" OFF)
option(BUILD_BROWSER_TESTS "Build C++ unit tests" ON)
set(WEBBROWSER_VERSION "3.0.2" CACHE STRING "Version string for Ultralight Browser packages")

include(CTest)

# Locate Ultralight SDK (defaults to local data/ directory)
set(ULTRALIGHT_SDK_ROOT "" CACHE PATH "Path to Ultralight SDK root (contains include, lib, bin)")
if(NOT ULTRALIGHT_SDK_ROOT)
    set(ULTRALIGHT_SDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/data")
endif()

# ---------------------------------------------------------------------------
# 1. Pure C++20 Core Engine Library (zero-overhead, testable standalone)
# ---------------------------------------------------------------------------
set(CORE_SOURCES
    "src/core/Version.h"
    "src/core/Utils.h"
    "src/core/Utils.cpp"
    "src/core/Settings.h"
    "src/core/Settings.cpp"
    "src/core/OmniboxEngine.h"
    "src/core/OmniboxEngine.cpp"
    "src/core/WorkspaceManager.h"
    "src/core/WorkspaceManager.cpp"
    "src/core/BookmarkStore.h"
    "src/core/BookmarkStore.cpp"
    "src/core/ChromiumImporter.h"
    "src/core/ChromiumImporter.cpp"
    "src/core/ExtensionManager.h"
    "src/core/ExtensionManager.cpp"
    "src/core/TerminalRunner.h"
    "src/core/TerminalRunner.cpp"
    "src/core/BuildManager.h"
    "src/core/BuildManager.cpp"
    "src/net/VpnTunnelManager.h"
    "src/net/VpnTunnelManager.cpp"
    "src/drm/DRMSettings.h"
    "src/drm/DRMSettings.cpp"
)

add_library(UltralightBrowserCore STATIC ${CORE_SOURCES})
target_include_directories(UltralightBrowserCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_definitions(UltralightBrowserCore PUBLIC
    ULB_VERSION_STRING="${WEBBROWSER_VERSION}"
)

if(WIN32)
    target_link_libraries(UltralightBrowserCore PUBLIC psapi shell32)
    target_compile_definitions(UltralightBrowserCore PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
endif()

if(MSVC)
    target_compile_options(UltralightBrowserCore PRIVATE /W3 /EHsc /utf-8 $<$<CONFIG:Release>:/O2>)
else()
    target_compile_options(UltralightBrowserCore PRIVATE -Wall -Wextra $<$<CONFIG:Release>:-O3>)
endif()

# ---------------------------------------------------------------------------
# 2. Native Ultralight Browser Executable
# ---------------------------------------------------------------------------
if(EXISTS "${ULTRALIGHT_SDK_ROOT}/include" AND (EXISTS "${ULTRALIGHT_SDK_ROOT}/lib" OR EXISTS "${ULTRALIGHT_SDK_ROOT}/bin"))
    find_library(APP_CORE_LIB NAMES AppCore PATHS "${ULTRALIGHT_SDK_ROOT}/lib" "${ULTRALIGHT_SDK_ROOT}/bin" NO_DEFAULT_PATH)
    find_library(ULTRALIGHT_LIB NAMES Ultralight PATHS "${ULTRALIGHT_SDK_ROOT}/lib" "${ULTRALIGHT_SDK_ROOT}/bin" NO_DEFAULT_PATH)
    find_library(ULTRALIGHT_CORE_LIB NAMES UltralightCore PATHS "${ULTRALIGHT_SDK_ROOT}/lib" "${ULTRALIGHT_SDK_ROOT}/bin" NO_DEFAULT_PATH)
    find_library(WEB_CORE_LIB NAMES WebCore PATHS "${ULTRALIGHT_SDK_ROOT}/lib" "${ULTRALIGHT_SDK_ROOT}/bin" NO_DEFAULT_PATH)
endif()

if(APP_CORE_LIB AND ULTRALIGHT_LIB AND ULTRALIGHT_CORE_LIB AND WEB_CORE_LIB)
    set(APP_ICON_ICO "")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/browser.ico")
        set(APP_ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/browser.ico")
    endif()
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/browser.rc" "${CMAKE_CURRENT_BINARY_DIR}/browser.rc" @ONLY)

    set(BROWSER_SOURCES
        "src/main.cpp"
        "src/core/DownloadManager.h"
        "src/core/DownloadManager.cpp"
        "src/net/AdBlocker.h"
        "src/net/AdBlocker.cpp"
        "src/drm/DRMWebViewTab.h"
        "src/drm/DRMWebViewTab.cpp"
        "src/drm/DRMWebViewManager.h"
        "src/drm/DRMWebViewManager.cpp"
        "src/ui/Tab.h"
        "src/ui/Tab.cpp"
        "src/ui/UI.h"
        "src/ui/UI.cpp"
        "src/ui/Browser.h"
        "src/ui/Browser.cpp"
    )

    if(WIN32)
        list(APPEND BROWSER_SOURCES
            "src/drm/DRMWebViewTab_windows.cpp"
            "${CMAKE_CURRENT_BINARY_DIR}/browser.rc"
        )
        add_executable(Ultralight-Browser WIN32 ${BROWSER_SOURCES})
    elseif(APPLE)
        list(APPEND BROWSER_SOURCES "src/drm/DRMWebViewTab_mac.mm")
        add_executable(Ultralight-Browser ${BROWSER_SOURCES})
    else()
        list(APPEND BROWSER_SOURCES "src/drm/DRMWebViewTab_linux.cpp")
        add_executable(Ultralight-Browser ${BROWSER_SOURCES})
    endif()

    target_include_directories(Ultralight-Browser PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${ULTRALIGHT_SDK_ROOT}/include"
    )

    target_link_libraries(Ultralight-Browser PRIVATE
        UltralightBrowserCore
        ${APP_CORE_LIB}
        ${ULTRALIGHT_LIB}
        ${ULTRALIGHT_CORE_LIB}
        ${WEB_CORE_LIB}
    )

    if(MSVC)
        target_compile_options(Ultralight-Browser PRIVATE /GR- /W3 /utf-8 $<$<CONFIG:Release>:/O2>)
    else()
        target_compile_options(Ultralight-Browser PRIVATE -fno-rtti $<$<CONFIG:Release>:-O3>)
    endif()

    if(WIN32)
        target_link_libraries(Ultralight-Browser PRIVATE dwmapi ole32 shlwapi)
    endif()

    # Platform DRM WebView native integration (zero bundled Chromium overhead)
    if(WIN32 AND MSVC)
        include(FetchContent)
        FetchContent_Declare(
            webview2
            URL https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.2739.15
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        FetchContent_MakeAvailable(webview2)
        set(WEBVIEW2_INCLUDE_DIR "${webview2_SOURCE_DIR}/build/native/include")
        if(CMAKE_GENERATOR_PLATFORM MATCHES "ARM64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64|aarch64")
            set(WEBVIEW2_LIB_DIR "${webview2_SOURCE_DIR}/build/native/arm64")
        else()
            set(WEBVIEW2_LIB_DIR "${webview2_SOURCE_DIR}/build/native/x64")
        endif()
        if(EXISTS "${WEBVIEW2_INCLUDE_DIR}/WebView2.h" AND EXISTS "${WEBVIEW2_LIB_DIR}/WebView2LoaderStatic.lib")
            message(STATUS "DRM Subsystem: Microsoft WebView2 SDK enabled (${WEBVIEW2_LIB_DIR})")
            target_include_directories(Ultralight-Browser PRIVATE "${WEBVIEW2_INCLUDE_DIR}")
            target_link_libraries(Ultralight-Browser PRIVATE "${WEBVIEW2_LIB_DIR}/WebView2LoaderStatic.lib")
        else()
            message(WARNING "WebView2 SDK not available; DRM tabs will fall back gracefully.")
        endif()
    elseif(APPLE)
        find_library(COCOA_FRAMEWORK Cocoa REQUIRED)
        find_library(WEBKIT_FRAMEWORK WebKit REQUIRED)
        find_library(FOUNDATION_FRAMEWORK Foundation REQUIRED)
        target_link_libraries(Ultralight-Browser PRIVATE
            ${COCOA_FRAMEWORK}
            ${WEBKIT_FRAMEWORK}
            ${FOUNDATION_FRAMEWORK}
            "-framework AppKit"
        )
    elseif(UNIX)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(GTK3 QUIET gtk+-3.0)
            pkg_check_modules(WEBKIT2 QUIET webkit2gtk-4.1)
            if(NOT WEBKIT2_FOUND)
                pkg_check_modules(WEBKIT2 QUIET webkit2gtk-4.0)
            endif()
            if(GTK3_FOUND AND WEBKIT2_FOUND)
                message(STATUS "DRM Subsystem: GTK3 + WebKit2GTK enabled")
                target_compile_definitions(Ultralight-Browser PRIVATE ULB_HAS_WEBKIT2GTK=1)
                target_include_directories(Ultralight-Browser PRIVATE ${GTK3_INCLUDE_DIRS} ${WEBKIT2_INCLUDE_DIRS})
                target_link_libraries(Ultralight-Browser PRIVATE ${GTK3_LIBRARIES} ${WEBKIT2_LIBRARIES})
            endif()
        endif()
    endif()

    if(APPLE OR UNIX)
        set_target_properties(Ultralight-Browser PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
    endif()

    # Post-build asset & runtime library staging
    add_custom_command(TARGET Ultralight-Browser POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:Ultralight-Browser>/assets"
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Ultralight-Browser>/assets/resources"
    )

    if(WIN32)
        foreach(_dll IN ITEMS AppCore.dll Ultralight.dll UltralightCore.dll WebCore.dll)
            if(EXISTS "${ULTRALIGHT_SDK_ROOT}/bin/${_dll}")
                add_custom_command(TARGET Ultralight-Browser POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ULTRALIGHT_SDK_ROOT}/bin/${_dll}" "$<TARGET_FILE_DIR:Ultralight-Browser>/${_dll}"
                )
            endif()
        endforeach()
        foreach(_icu IN ITEMS icudt67l.dat cacert.pem)
            if(EXISTS "${ULTRALIGHT_SDK_ROOT}/bin/ICU/${_icu}")
                add_custom_command(TARGET Ultralight-Browser POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ULTRALIGHT_SDK_ROOT}/bin/ICU/${_icu}" "$<TARGET_FILE_DIR:Ultralight-Browser>/assets/resources/${_icu}"
                )
            endif()
        endforeach()
    elseif(APPLE)
        file(GLOB _mac_libs "${ULTRALIGHT_SDK_ROOT}/lib/*.dylib*" "${ULTRALIGHT_SDK_ROOT}/bin/*.dylib*")
        foreach(_lib ${_mac_libs})
            add_custom_command(TARGET Ultralight-Browser POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_lib}" "$<TARGET_FILE_DIR:Ultralight-Browser>/"
            )
        endforeach()
        file(GLOB _icu_files "${ULTRALIGHT_SDK_ROOT}/bin/ICU/*" "${ULTRALIGHT_SDK_ROOT}/lib/ICU/*" "${ULTRALIGHT_SDK_ROOT}/resources/*")
        foreach(_f ${_icu_files})
            if(NOT IS_DIRECTORY "${_f}")
                add_custom_command(TARGET Ultralight-Browser POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_f}" "$<TARGET_FILE_DIR:Ultralight-Browser>/assets/resources/"
                )
            endif()
        endforeach()
    elseif(UNIX)
        file(GLOB _lin_libs "${ULTRALIGHT_SDK_ROOT}/lib/*.so*" "${ULTRALIGHT_SDK_ROOT}/bin/*.so*")
        foreach(_lib ${_lin_libs})
            add_custom_command(TARGET Ultralight-Browser POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_lib}" "$<TARGET_FILE_DIR:Ultralight-Browser>/"
            )
        endforeach()
        file(GLOB _icu_files "${ULTRALIGHT_SDK_ROOT}/bin/ICU/*" "${ULTRALIGHT_SDK_ROOT}/lib/ICU/*" "${ULTRALIGHT_SDK_ROOT}/resources/*")
        foreach(_f ${_icu_files})
            if(NOT IS_DIRECTORY "${_f}")
                add_custom_command(TARGET Ultralight-Browser POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_f}" "$<TARGET_FILE_DIR:Ultralight-Browser>/assets/resources/"
                )
            endif()
        endforeach()
    endif()

    # Install & CPack rules
    set(INSTALL_DIR_NAME "UltralightBrowser")
    install(TARGETS Ultralight-Browser RUNTIME DESTINATION ${INSTALL_DIR_NAME})
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets" DESTINATION ${INSTALL_DIR_NAME})
    if(WIN32)
        file(GLOB _inst_dlls "${ULTRALIGHT_SDK_ROOT}/bin/*.dll")
        if(_inst_dlls)
            install(FILES ${_inst_dlls} DESTINATION ${INSTALL_DIR_NAME})
        endif()
        file(GLOB _inst_icu "${ULTRALIGHT_SDK_ROOT}/bin/ICU/icudt*.dat" "${ULTRALIGHT_SDK_ROOT}/bin/ICU/cacert.pem")
        if(_inst_icu)
            install(FILES ${_inst_icu} DESTINATION ${INSTALL_DIR_NAME}/assets/resources)
        endif()
    elseif(APPLE)
        file(GLOB _inst_dylibs "${ULTRALIGHT_SDK_ROOT}/lib/*.dylib*" "${ULTRALIGHT_SDK_ROOT}/bin/*.dylib*")
        if(_inst_dylibs)
            install(FILES ${_inst_dylibs} DESTINATION ${INSTALL_DIR_NAME})
        endif()
        file(GLOB _inst_icu "${ULTRALIGHT_SDK_ROOT}/resources/icudt*.dat" "${ULTRALIGHT_SDK_ROOT}/resources/cacert.pem" "${ULTRALIGHT_SDK_ROOT}/bin/ICU/*")
        if(_inst_icu)
            install(FILES ${_inst_icu} DESTINATION ${INSTALL_DIR_NAME}/assets/resources)
        endif()
    elseif(UNIX)
        file(GLOB _inst_sos "${ULTRALIGHT_SDK_ROOT}/lib/*.so*" "${ULTRALIGHT_SDK_ROOT}/bin/*.so*")
        if(_inst_sos)
            install(FILES ${_inst_sos} DESTINATION ${INSTALL_DIR_NAME})
        endif()
        file(GLOB _inst_icu "${ULTRALIGHT_SDK_ROOT}/resources/icudt*.dat" "${ULTRALIGHT_SDK_ROOT}/resources/cacert.pem" "${ULTRALIGHT_SDK_ROOT}/bin/ICU/*")
        if(_inst_icu)
            install(FILES ${_inst_icu} DESTINATION ${INSTALL_DIR_NAME}/assets/resources)
        endif()
    endif()
else()
    message(WARNING "Ultralight SDK not found under ${ULTRALIGHT_SDK_ROOT}. Building core library and unit tests only.")
endif()

# ---------------------------------------------------------------------------
# 3. Standalone Unit Tests (Zero external dependencies, fast CTest execution)
# ---------------------------------------------------------------------------
if(BUILD_BROWSER_TESTS)
    enable_testing()
    add_executable(UltralightCoreTests
        "tests/CoreTests.cpp"
    )
    target_link_libraries(UltralightCoreTests PRIVATE UltralightBrowserCore)
    add_test(NAME UltralightCoreTests COMMAND UltralightCoreTests)
endif()

# ---------------------------------------------------------------------------
# 4. CPack Packaging
# ---------------------------------------------------------------------------
set(CPACK_PACKAGE_NAME "Ultralight-Browser")
set(CPACK_PACKAGE_VENDOR "Ultralight Browser Open Source")
set(CPACK_PACKAGE_VERSION "${WEBBROWSER_VERSION}")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_PACKAGE_CONTACT "przemek.orlowski@outlook.com")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Ultralight Browser <przemek.orlowski@outlook.com>")

if(CMAKE_GENERATOR_PLATFORM MATCHES "ARM64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64|aarch64|arm64")
    set(ARCH_SUFFIX "arm64")
elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(ARCH_SUFFIX "x64")
else()
    set(ARCH_SUFFIX "${CMAKE_SYSTEM_PROCESSOR}")
endif()

if(WIN32)
    set(OS_NAME "Windows")
    if(NOT DEFINED CPACK_GENERATOR)
        if(CREATE_INSTALLER)
            set(CPACK_GENERATOR "ZIP;NSIS")
        else()
            set(CPACK_GENERATOR "ZIP")
        endif()
    endif()
elseif(APPLE)
    set(OS_NAME "macOS")
    if(NOT DEFINED CPACK_GENERATOR)
        set(CPACK_GENERATOR "TGZ")
    endif()
else()
    set(OS_NAME "Linux")
    if(NOT DEFINED CPACK_GENERATOR)
        set(CPACK_GENERATOR "TGZ")
    endif()
endif()

set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${CPACK_PACKAGE_VERSION}-${OS_NAME}-${ARCH_SUFFIX}")
include(CPack)
