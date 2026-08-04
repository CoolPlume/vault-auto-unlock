cmake_minimum_required(VERSION 3.30)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR
        "In-source builds are disabled. Select a CMake preset in CLion.")
endif()

if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()

# Release metadata is the only editable source for the shipped identity and
# version.  CMake still owns the shared/backend test graph, so read the same
# manifest here instead of maintaining a second project version.
set(OPA_RELEASE_METADATA_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/release/release.json")
if(NOT EXISTS "${OPA_RELEASE_METADATA_PATH}")
    message(FATAL_ERROR "Canonical release metadata was not found: ${OPA_RELEASE_METADATA_PATH}")
endif()
file(READ "${OPA_RELEASE_METADATA_PATH}" OPA_RELEASE_METADATA_JSON)
foreach(OPA_METADATA_FIELD IN ITEMS
    productName executableName bundleIdentifier semanticVersion publishDate buildSequence)
    string(JSON OPA_METADATA_VALUE ERROR_VARIABLE OPA_METADATA_ERROR
        GET "${OPA_RELEASE_METADATA_JSON}" ${OPA_METADATA_FIELD})
    if(OPA_METADATA_ERROR OR OPA_METADATA_VALUE STREQUAL "")
        message(FATAL_ERROR
            "release/release.json is missing ${OPA_METADATA_FIELD}")
    endif()
    set(OPA_METADATA_${OPA_METADATA_FIELD} "${OPA_METADATA_VALUE}")
endforeach()
if(NOT OPA_METADATA_productName STREQUAL "Vault Auto Unlock" OR
   NOT OPA_METADATA_executableName STREQUAL "VaultAutoUnlock" OR
   NOT OPA_METADATA_bundleIdentifier STREQUAL "com.ziruo.vaultautounlock")
    message(FATAL_ERROR "release/release.json has an unexpected Vault Auto Unlock identity")
endif()
if(NOT OPA_METADATA_semanticVersion MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "release/release.json semanticVersion must be x.y.z")
endif()
if(OPA_METADATA_buildSequence LESS 0 OR OPA_METADATA_buildSequence GREATER 65535)
    message(FATAL_ERROR "release/release.json buildSequence is outside the supported range")
endif()
if(OPA_METADATA_buildSequence EQUAL 0)
    set(OPA_MAC_BUILD_VERSION "${OPA_METADATA_publishDate}")
else()
    set(OPA_MAC_BUILD_VERSION
        "${OPA_METADATA_publishDate}.${OPA_METADATA_buildSequence}")
endif()
set(OPA_DISPLAY_VERSION
    "${OPA_METADATA_publishDate} (${OPA_METADATA_semanticVersion})")

project(
    VaultAutoUnlock
    VERSION ${OPA_METADATA_semanticVersion}
    LANGUAGES CXX
)

include(CTest)

option(
    OPA_SKIP_CONFIGURE_LAYER_CHECKS
    "Skip configure-time source scans on virtualized filesystems"
    OFF
)

# This project does not use C++ modules; disabling dependency scanning also
# avoids CLion/Ninja failures when clang-scan-deps is not bundled.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# Select the operating-system backend once, at the beginning of the build.
# The common source files below never need platform conditionals.
if(WIN32)
    if(NOT MSVC)
        message(FATAL_ERROR
            "Windows builds require the 64-bit Visual Studio/MSVC toolchain.")
    endif()

    set(OPA_PLATFORM_NAME "windows")
elseif(APPLE)
    enable_language(OBJCXX)

    set(OPA_PLATFORM_NAME "macos")
    set(OPA_PLATFORM_SOURCES
        platform/macos/resources/AppIcon.icns
    )
    set_source_files_properties(
        platform/macos/resources/AppIcon.icns
        PROPERTIES MACOSX_PACKAGE_LOCATION Resources
    )

    find_library(APPKIT_FRAMEWORK AppKit REQUIRED)
    find_library(
        APPLICATION_SERVICES_FRAMEWORK
        ApplicationServices
        REQUIRED
    )
    find_library(FOUNDATION_FRAMEWORK Foundation REQUIRED)
    find_library(SECURITY_FRAMEWORK Security REQUIRED)
    find_library(USER_NOTIFICATIONS_FRAMEWORK UserNotifications REQUIRED)
    find_library(
        SERVICE_MANAGEMENT_FRAMEWORK
        ServiceManagement
        REQUIRED
    )
else()
    message(FATAL_ERROR
        "VaultAutoUnlock supports only Windows and macOS.")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "A 64-bit toolchain is required.")
endif()

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

function(opa_configure_shared_target target)
    target_include_directories(
        ${target}
        PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_compile_features(${target} PUBLIC cxx_std_23)
    set_target_properties(
        ${target}
        PROPERTIES
            CXX_EXTENSIONS OFF
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED YES
    )

    if(MSVC)
        set_target_properties(
            ${target}
            PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded"
        )
        target_compile_options(
            ${target}
            PRIVATE
                /nologo
                /EHsc
                /W4
                /utf-8
                /sdl
                /std:c++latest
                /permissive-
                /Zc:__cplusplus
        )
    elseif(APPLE)
        target_compile_options(
            ${target}
            PRIVATE
                -Wall
                -Wextra
                -Wpedantic
                -Wconversion
                -Wshadow
        )
    endif()
endfunction()

function(opa_configure_macos_target target)
    opa_configure_shared_target(${target})
    set_target_properties(
        ${target}
        PROPERTIES
            OBJCXX_EXTENSIONS OFF
            OBJCXX_STANDARD 23
            OBJCXX_STANDARD_REQUIRED YES
    )
    target_compile_options(
        ${target}
        PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>"
    )
endfunction()

function(opa_forbid_layer_includes target)
    if(OPA_SKIP_CONFIGURE_LAYER_CHECKS)
        return()
    endif()

    get_target_property(target_sources ${target} SOURCES)
    foreach(source IN LISTS target_sources)
        if(IS_ABSOLUTE "${source}")
            set(source_path "${source}")
        else()
            set(source_path "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
        endif()
        if(NOT EXISTS "${source_path}")
            continue()
        endif()

        file(READ "${source_path}" source_text)
        foreach(forbidden_prefix IN LISTS ARGN)
            string(FIND
                "${source_text}"
                "#include \"${forbidden_prefix}"
                quoted_include
            )
            string(FIND
                "${source_text}"
                "#include <${forbidden_prefix}"
                angled_include
            )
            if(NOT quoted_include EQUAL -1 OR
               NOT angled_include EQUAL -1)
                message(FATAL_ERROR
                    "${target} source ${source} crosses its layer boundary "
                    "with an include from ${forbidden_prefix}")
            endif()
        endforeach()
    endforeach()
endfunction()

add_library(
    opa_domain STATIC
    domain/settings.cpp
    domain/settings.h
    domain/unlock_state.h
)
opa_configure_shared_target(opa_domain)
opa_forbid_layer_includes(
    opa_domain
    "application/"
    "management/"
    "entrypoints/"
    "platform/"
    "app/"
)

add_library(
    opa_application_settings_codec STATIC
    application/settings/settings_codec.cpp
    application/settings/settings_codec.h
)
opa_configure_shared_target(opa_application_settings_codec)
target_link_libraries(opa_application_settings_codec PUBLIC opa_domain)
opa_forbid_layer_includes(
    opa_application_settings_codec
    "management/"
    "entrypoints/"
    "platform/"
    "app/"
)

add_library(
    opa_application_launch STATIC
    application/launch/launch_plan.cpp
    application/launch/launch_plan.h
)
opa_configure_shared_target(opa_application_launch)
target_link_libraries(opa_application_launch PUBLIC opa_domain)
opa_forbid_layer_includes(
    opa_application_launch
    "management/"
    "entrypoints/"
    "platform/"
    "app/"
)

add_library(
    opa_application STATIC
    application/lifecycle/application_lifecycle.cpp
    application/lifecycle/application_lifecycle.h
    application/results/last_result_code.cpp
    application/results/last_result_code.h
    application/results/last_result_store.h
    application/settings/settings_store.h
    application/startup/startup_registration.h
    application/update/stable_update_provider.cpp
    application/update/stable_update_provider.h
    application/application_core.cpp
    application/application_core.h
    application/capabilities.cpp
    application/capabilities.h
    application/error.h
    application/unlock_service.cpp
    application/unlock_service.h
)
opa_configure_shared_target(opa_application)
target_link_libraries(
    opa_application
    PUBLIC opa_domain opa_application_launch
)
opa_forbid_layer_includes(
    opa_application
    "management/"
    "entrypoints/"
    "platform/"
    "app/"
)

add_library(
    opa_management STATIC
    management/scheduled_management_operation_host.cpp
    management/scheduled_management_operation_host.h
    management/presentation_model.cpp
    management/presentation_model.h
    management/close_flow.h
    management/management_operation_host.h
    management/management_session.cpp
    management/management_session.h
)
opa_configure_shared_target(opa_management)
target_link_libraries(opa_management PUBLIC opa_application)
opa_forbid_layer_includes(
    opa_management
    "entrypoints/"
    "platform/"
    "app/"
)

add_library(
    opa_cli STATIC
    entrypoints/cli/cli_contract.cpp
    entrypoints/cli/cli_contract.h
)
opa_configure_shared_target(opa_cli)
target_link_libraries(opa_cli PUBLIC opa_application)
opa_forbid_layer_includes(
    opa_cli
    "management/"
    "platform/"
    "app/"
)

if(APPLE)
    add_library(
        opa_macos_settings_store STATIC
        platform/macos/settings_macos.h
        platform/macos/settings_macos.cpp
        platform/macos/ui_smoke_mode_macos.h
        platform/macos/ui_smoke_mode_macos.cpp
    )
    opa_configure_macos_target(opa_macos_settings_store)
    target_compile_definitions(
        opa_macos_settings_store
        PRIVATE "OPA_PROJECT_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}\""
    )
    target_link_libraries(
        opa_macos_settings_store
        PUBLIC
            opa_application
            opa_application_settings_codec
    )
    opa_forbid_layer_includes(
        opa_macos_settings_store
        "management/"
        "entrypoints/"
        "app/"
    )

    add_library(
        opa_macos_last_result_store STATIC
        platform/macos/last_result_store_macos.h
        platform/macos/last_result_store_macos.cpp
    )
    opa_configure_macos_target(opa_macos_last_result_store)
    target_link_libraries(
        opa_macos_last_result_store
        PUBLIC opa_application
        PRIVATE opa_macos_settings_store
    )
    opa_forbid_layer_includes(
        opa_macos_last_result_store
        "management/"
        "entrypoints/"
        "app/"
    )

    add_library(
        opa_macos_startup_registration STATIC
        platform/macos/startup_registration_macos.h
        platform/macos/startup_registration_macos.mm
    )
    opa_configure_macos_target(opa_macos_startup_registration)
    target_link_libraries(
        opa_macos_startup_registration
        PUBLIC opa_application
        PRIVATE
            ${FOUNDATION_FRAMEWORK}
            ${SERVICE_MANAGEMENT_FRAMEWORK}
    )
    opa_forbid_layer_includes(
        opa_macos_startup_registration
        "management/"
        "entrypoints/"
        "app/"
    )

    add_library(
        opa_macos_operation_gate STATIC
        platform/macos/operation_gate_macos.h
        platform/macos/operation_gate_macos.cpp
    )
    opa_configure_macos_target(opa_macos_operation_gate)
    target_link_libraries(
        opa_macos_operation_gate
        PUBLIC opa_application
        PRIVATE opa_macos_settings_store
    )
    opa_forbid_layer_includes(
        opa_macos_operation_gate
        "management/"
        "entrypoints/"
        "app/"
    )

    add_library(
        opa_macos_accessibility_authorization STATIC
        platform/macos/accessibility_authorization_macos.h
        platform/macos/accessibility_authorization_macos.mm
    )
    opa_configure_macos_target(opa_macos_accessibility_authorization)
    target_link_libraries(
        opa_macos_accessibility_authorization
        PUBLIC opa_macos_settings_store
        PRIVATE
            ${APPLICATION_SERVICES_FRAMEWORK}
            ${FOUNDATION_FRAMEWORK}
    )
    opa_forbid_layer_includes(
        opa_macos_accessibility_authorization
        "management/"
        "entrypoints/"
        "app/"
    )

    add_library(
        opa_macos_unlock_platform STATIC
        platform/macos/process_verify.h
        platform/macos/process_verify.mm
        platform/macos/unlock_platform_macos.h
        platform/macos/unlock_platform_macos.mm
    )
    opa_configure_macos_target(opa_macos_unlock_platform)
    target_link_libraries(
        opa_macos_unlock_platform
        PUBLIC opa_application
        PRIVATE
            opa_macos_accessibility_authorization
            ${APPKIT_FRAMEWORK}
            ${APPLICATION_SERVICES_FRAMEWORK}
            ${SECURITY_FRAMEWORK}
    )
    opa_forbid_layer_includes(
        opa_macos_unlock_platform
        "management/"
        "entrypoints/"
        "app/"
    )

    add_library(
        opa_macos_management_operation_host STATIC
        platform/macos/management_operation_host_macos.h
        platform/macos/management_operation_host_macos.mm
    )
    opa_configure_macos_target(opa_macos_management_operation_host)
    target_link_libraries(
        opa_macos_management_operation_host
        PUBLIC opa_management
        PRIVATE ${FOUNDATION_FRAMEWORK}
    )

    add_library(
        opa_macos_management_layout STATIC
        platform/macos/management_layout_macos.h
        platform/macos/management_layout_macos.cpp
    )
    opa_configure_macos_target(opa_macos_management_layout)
    target_link_libraries(
        opa_macos_management_layout
        PUBLIC opa_management
    )

    add_library(
        opa_macos_compatibility STATIC
        platform/macos/macos_compatibility.h
        platform/macos/macos_compatibility.mm
    )
    opa_configure_macos_target(opa_macos_compatibility)
    target_link_libraries(
        opa_macos_compatibility
        PUBLIC opa_application_launch
        PRIVATE ${FOUNDATION_FRAMEWORK}
    )
    opa_forbid_layer_includes(
        opa_macos_compatibility
        "management/"
        "entrypoints/"
        "app/"
    )

    add_library(
        opa_macos_resident_surface STATIC
        platform/macos/resident_surface_macos.h
        platform/macos/resident_surface_macos.mm
    )
    opa_configure_macos_target(opa_macos_resident_surface)
    target_link_libraries(
        opa_macos_resident_surface
        PRIVATE ${APPKIT_FRAMEWORK}
    )

    add_library(
        opa_macos_command_runtime STATIC
        app/macos/command_runtime_macos.h
        app/macos/command_runtime_macos.cpp
    )
    opa_configure_macos_target(opa_macos_command_runtime)
    target_link_libraries(
        opa_macos_command_runtime
        PUBLIC
            opa_application
            opa_macos_accessibility_authorization
        PRIVATE
            opa_macos_last_result_store
            opa_macos_operation_gate
            opa_macos_startup_registration
            opa_macos_unlock_platform
    )

    add_library(
        opa_macos_application_runtime STATIC
        app/macos/application_runtime_macos.h
        app/macos/application_runtime_macos.cpp
    )
    opa_configure_macos_target(opa_macos_application_runtime)
    target_link_libraries(
        opa_macos_application_runtime
        PUBLIC
            opa_management
            opa_macos_accessibility_authorization
            opa_macos_management_operation_host
        PRIVATE
            opa_macos_last_result_store
            opa_macos_operation_gate
            opa_macos_settings_store
            opa_macos_startup_registration
            opa_macos_unlock_platform
    )

    add_library(
        opa_macos_management_window STATIC
        platform/macos/management_window_macos.h
        platform/macos/management_window_macos.mm
        platform/macos/navigation_sidebar_macos.h
        platform/macos/navigation_sidebar_macos.mm
    )
    opa_configure_macos_target(opa_macos_management_window)
    target_link_libraries(
        opa_macos_management_window
        PUBLIC
            opa_management
            opa_macos_application_runtime
            opa_macos_management_layout
            opa_macos_resident_surface
        PRIVATE
            ${APPKIT_FRAMEWORK}
            ${FOUNDATION_FRAMEWORK}
            ${USER_NOTIFICATIONS_FRAMEWORK}
    )

    add_library(
        opa_macos_application STATIC
        platform/macos/application_macos.h
        platform/macos/application_macos.mm
    )
    opa_configure_macos_target(opa_macos_application)
    target_link_libraries(
        opa_macos_application
        PUBLIC
            opa_cli
            opa_macos_command_runtime
            opa_macos_management_window
        PRIVATE
            ${FOUNDATION_FRAMEWORK}
            opa_macos_compatibility
    )
endif()

# Windows production builds use windows/VaultAutoUnlock.vcxproj.
if(APPLE)
    set(OPA_COMMON_SOURCES
        OnePasswordAutoUnlock.cpp
        platform/platform_select.h
    )
    set(OPA_PROJECT_FILES
        README.md
        CMakePresets.json
        .editorconfig
        .clang-format
        .gitignore
    )

    add_executable(
        VaultAutoUnlock
        ${OPA_COMMON_SOURCES}
        ${OPA_PLATFORM_SOURCES}
        ${OPA_PROJECT_FILES}
    )

    set_source_files_properties(
        ${OPA_PROJECT_FILES}
        PROPERTIES HEADER_FILE_ONLY TRUE
    )

    target_include_directories(
        VaultAutoUnlock
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    target_link_libraries(
        VaultAutoUnlock
        PRIVATE opa_macos_application
    )

    target_compile_features(
        VaultAutoUnlock
        PRIVATE cxx_std_23
    )

    set_target_properties(
        VaultAutoUnlock
        PROPERTIES
            CXX_EXTENSIONS OFF
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED YES
            OUTPUT_NAME "${OPA_METADATA_executableName}"
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_BUNDLE_NAME "${OPA_METADATA_productName}"
            MACOSX_BUNDLE_GUI_IDENTIFIER
                "${OPA_METADATA_bundleIdentifier}"
            MACOSX_BUNDLE_BUNDLE_VERSION
                "${OPA_MAC_BUILD_VERSION}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING
                "${OPA_METADATA_semanticVersion}"
            MACOSX_BUNDLE_INFO_PLIST
                "${CMAKE_CURRENT_SOURCE_DIR}/platform/macos/Info.plist.in"
            OBJCXX_EXTENSIONS OFF
            OBJCXX_STANDARD 23
            OBJCXX_STANDARD_REQUIRED YES
            XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC YES
    )

    target_compile_options(
        VaultAutoUnlock
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
            "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>"
            "$<$<CONFIG:Release>:-O2>"
    )

    target_link_libraries(
        VaultAutoUnlock
        PRIVATE
            ${APPKIT_FRAMEWORK}
            ${APPLICATION_SERVICES_FRAMEWORK}
            ${FOUNDATION_FRAMEWORK}
            ${SECURITY_FRAMEWORK}
            ${SERVICE_MANAGEMENT_FRAMEWORK}
            ${USER_NOTIFICATIONS_FRAMEWORK}
    )

    find_program(CODESIGN_EXECUTABLE codesign REQUIRED)
    add_custom_command(
        TARGET VaultAutoUnlock
        POST_BUILD
        COMMAND
            "${CODESIGN_EXECUTABLE}"
            --force
            --options runtime
            --sign -
            --timestamp=none
            "$<TARGET_BUNDLE_DIR:VaultAutoUnlock>"
        COMMENT "Ad-hoc signing Vault Auto Unlock.app"
        VERBATIM
    )
endif()

if(BUILD_TESTING)
    add_executable(
        OnePasswordAutoUnlockScheduledOperationHostTests
        tests/scheduled_management_operation_host_tests.cpp
    )
    opa_configure_shared_target(
        OnePasswordAutoUnlockScheduledOperationHostTests
    )
    target_link_libraries(
        OnePasswordAutoUnlockScheduledOperationHostTests
        PRIVATE opa_management
    )
    set_target_properties(
        OnePasswordAutoUnlockScheduledOperationHostTests
        PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(
        NAME scheduled-operation-host
        COMMAND OnePasswordAutoUnlockScheduledOperationHostTests
    )

    add_executable(
        OnePasswordAutoUnlockLaunchPlanTests
        tests/launch_plan_tests.cpp
    )
    opa_configure_shared_target(OnePasswordAutoUnlockLaunchPlanTests)
    target_link_libraries(
        OnePasswordAutoUnlockLaunchPlanTests
        PRIVATE opa_application_launch
    )
    set_target_properties(
        OnePasswordAutoUnlockLaunchPlanTests
        PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(
        NAME launch-plan
        COMMAND OnePasswordAutoUnlockLaunchPlanTests
    )

    add_executable(
        OnePasswordAutoUnlockCoreTests
        tests/core_tests.cpp
    )
    target_link_libraries(
        OnePasswordAutoUnlockCoreTests
        PRIVATE opa_cli opa_management opa_application_settings_codec
    )
    target_compile_features(
        OnePasswordAutoUnlockCoreTests
        PRIVATE cxx_std_23
    )
    set_target_properties(
        OnePasswordAutoUnlockCoreTests
        PROPERTIES
            CXX_EXTENSIONS OFF
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED YES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(MSVC)
        set_target_properties(
            OnePasswordAutoUnlockCoreTests
            PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded"
        )
        target_compile_options(
            OnePasswordAutoUnlockCoreTests
            PRIVATE
                /nologo
                /EHsc
                /W4
                /utf-8
                /sdl
                /std:c++latest
                /permissive-
                /Zc:__cplusplus
        )
    elseif(APPLE)
        target_compile_options(
            OnePasswordAutoUnlockCoreTests
            PRIVATE
                -Wall
                -Wextra
                -Wpedantic
                -Wconversion
                -Wshadow
        )
    endif()
    add_test(
        NAME core
        COMMAND OnePasswordAutoUnlockCoreTests
    )
endif()

if(BUILD_TESTING AND WIN32)
    find_program(
        OPA_POWERSHELL_EXECUTABLE
        NAMES pwsh.exe powershell.exe
        REQUIRED
    )
    add_test(
        NAME windows-msbuild-contract
        COMMAND
            "${OPA_POWERSHELL_EXECUTABLE}"
            -NoLogo
            -NoProfile
            -NonInteractive
            -ExecutionPolicy Bypass
            -File
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/windows_msbuild_contract_tests.ps1"
            -ProjectPath
            "${CMAKE_CURRENT_SOURCE_DIR}/windows/VaultAutoUnlock.vcxproj"
    )
    add_test(
        NAME windows-winui-shell-contract
        COMMAND
            "${OPA_POWERSHELL_EXECUTABLE}"
            -NoLogo
            -NoProfile
            -NonInteractive
            -ExecutionPolicy Bypass
            -File
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/windows_winui_shell_contract_tests.ps1"
            -XamlPath
            "${CMAKE_CURRENT_SOURCE_DIR}/windows/app/MainWindow.xaml"
            -ProjectPath
            "${CMAKE_CURRENT_SOURCE_DIR}/windows/VaultAutoUnlock.vcxproj"
    )

    add_executable(
        OnePasswordAutoUnlockWindowsCompatibilityTests
        tests/windows_compatibility_tests.cpp
        platform/windows/windows_compatibility.cpp
        platform/windows/windows_compatibility.h
    )
    opa_configure_shared_target(
        OnePasswordAutoUnlockWindowsCompatibilityTests
    )
    target_link_libraries(
        OnePasswordAutoUnlockWindowsCompatibilityTests
        PRIVATE opa_application_launch
    )
    set_target_properties(
        OnePasswordAutoUnlockWindowsCompatibilityTests
        PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(
        NAME windows-compatibility
        COMMAND OnePasswordAutoUnlockWindowsCompatibilityTests
    )

    add_executable(
        OnePasswordAutoUnlockWindowsUiActivationMailboxTests
        tests/ui_activation_mailbox_windows_tests.cpp
        app/windows/ui_activation_mailbox.cpp
        app/windows/ui_activation_mailbox.h
    )
    opa_configure_shared_target(
        OnePasswordAutoUnlockWindowsUiActivationMailboxTests
    )
    set_target_properties(
        OnePasswordAutoUnlockWindowsUiActivationMailboxTests
        PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(
        NAME ui-activation-mailbox-windows
        COMMAND OnePasswordAutoUnlockWindowsUiActivationMailboxTests
    )

    add_executable(
        OnePasswordAutoUnlockWindowsWindowPlacementTests
        tests/window_placement_windows_tests.cpp
        platform/windows/window_placement_windows.cpp
        platform/windows/window_placement_windows.h
    )
    opa_configure_shared_target(
        OnePasswordAutoUnlockWindowsWindowPlacementTests
    )
    set_target_properties(
        OnePasswordAutoUnlockWindowsWindowPlacementTests
        PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(
        NAME window-placement-windows
        COMMAND OnePasswordAutoUnlockWindowsWindowPlacementTests
    )

    add_executable(
        OnePasswordAutoUnlockWindowsUiProbe
        EXCLUDE_FROM_ALL
        tests/windows_uia_probe.cpp
    )
    target_compile_features(
        OnePasswordAutoUnlockWindowsUiProbe
        PRIVATE cxx_std_23
    )
    set_target_properties(
        OnePasswordAutoUnlockWindowsUiProbe
        PROPERTIES
            CXX_EXTENSIONS OFF
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED YES
            MSVC_RUNTIME_LIBRARY "MultiThreaded"
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    target_compile_definitions(
        OnePasswordAutoUnlockWindowsUiProbe
        PRIVATE
            UNICODE
            _UNICODE
            WIN32_LEAN_AND_MEAN
            NOMINMAX
    )
    target_compile_options(
        OnePasswordAutoUnlockWindowsUiProbe
        PRIVATE
            /nologo
            /EHsc
            /W4
            /utf-8
            /sdl
            /permissive-
            /Zc:__cplusplus
            /std:c++latest
    )
    target_link_libraries(
        OnePasswordAutoUnlockWindowsUiProbe
        PRIVATE UIAutomationCore.lib Ole32.lib OleAut32.lib
    )

    add_executable(
        OnePasswordAutoUnlockSettingsTests
        tests/settings_windows_tests.cpp
        platform/windows/application_services_windows.cpp
        platform/windows/application_services_windows.h
        platform/windows/settings_windows.cpp
        platform/windows/settings_windows.h
        platform/windows/startup_windows.cpp
        platform/windows/startup_windows.h
    )
    target_include_directories(
        OnePasswordAutoUnlockSettingsTests
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_compile_features(
        OnePasswordAutoUnlockSettingsTests
        PRIVATE cxx_std_23
    )
    set_target_properties(
        OnePasswordAutoUnlockSettingsTests
        PROPERTIES
            CXX_EXTENSIONS OFF
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED YES
            MSVC_RUNTIME_LIBRARY "MultiThreaded"
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    target_compile_definitions(
        OnePasswordAutoUnlockSettingsTests
        PRIVATE
            UNICODE
            _UNICODE
            WIN32_LEAN_AND_MEAN
            NOMINMAX
    )
    target_compile_options(
        OnePasswordAutoUnlockSettingsTests
        PRIVATE
            /nologo
            /EHsc
            /W4
            /utf-8
            /sdl
            /permissive-
            /Zc:__cplusplus
            /std:c++latest
    )
    target_link_libraries(
        OnePasswordAutoUnlockSettingsTests
        PRIVATE opa_application opa_application_settings_codec Advapi32.lib
    )
    add_test(
        NAME settings-windows
        COMMAND OnePasswordAutoUnlockSettingsTests
    )
endif()

if(BUILD_TESTING AND APPLE)
    add_executable(
        OnePasswordAutoUnlockMacRunningApplicationProbe
        MACOSX_BUNDLE
        tests/fixtures/running_application_probe_macos.mm
    )
    opa_configure_macos_target(
        OnePasswordAutoUnlockMacRunningApplicationProbe
    )
    target_link_libraries(
        OnePasswordAutoUnlockMacRunningApplicationProbe
        PRIVATE ${FOUNDATION_FRAMEWORK}
    )
    set_target_properties(
        OnePasswordAutoUnlockMacRunningApplicationProbe
        PROPERTIES
            MACOSX_BUNDLE_BUNDLE_NAME "Running Application Probe"
            MACOSX_BUNDLE_GUI_IDENTIFIER
                "com.ziruo.vaultautounlock.tests.running-application-probe"
            MACOSX_BUNDLE_BUNDLE_VERSION "1"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0"
            MACOSX_BUNDLE_INFO_PLIST
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/RunningApplicationProbe-Info.plist.in"
    )
    add_custom_command(
        TARGET OnePasswordAutoUnlockMacRunningApplicationProbe
        POST_BUILD
        COMMAND
            "${CODESIGN_EXECUTABLE}"
            --force
            --sign -
            --timestamp=none
            "$<TARGET_BUNDLE_DIR:OnePasswordAutoUnlockMacRunningApplicationProbe>"
        COMMENT "Ad-hoc signing the running application test probe"
        VERBATIM
    )

    add_executable(
        OnePasswordAutoUnlockMacRunningApplicationDiscoveryTests
        tests/running_application_discovery_macos_tests.mm
    )
    opa_configure_macos_target(
        OnePasswordAutoUnlockMacRunningApplicationDiscoveryTests
    )
    target_link_libraries(
        OnePasswordAutoUnlockMacRunningApplicationDiscoveryTests
        PRIVATE opa_macos_unlock_platform ${APPKIT_FRAMEWORK}
    )
    add_dependencies(
        OnePasswordAutoUnlockMacRunningApplicationDiscoveryTests
        OnePasswordAutoUnlockMacRunningApplicationProbe
    )
    set_target_properties(
        OnePasswordAutoUnlockMacRunningApplicationDiscoveryTests
        PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(
        NAME running-application-discovery-macos
        COMMAND
            OnePasswordAutoUnlockMacRunningApplicationDiscoveryTests
            "$<TARGET_BUNDLE_DIR:OnePasswordAutoUnlockMacRunningApplicationProbe>"
    )
    set_tests_properties(
        running-application-discovery-macos
        PROPERTIES TIMEOUT 5
    )

    add_executable(
        OnePasswordAutoUnlockMacCompatibilityTests
        tests/macos_compatibility_tests.mm
    )
    opa_configure_macos_target(
        OnePasswordAutoUnlockMacCompatibilityTests
    )
    target_link_libraries(
        OnePasswordAutoUnlockMacCompatibilityTests
        PRIVATE opa_macos_compatibility
    )
    set_target_properties(
        OnePasswordAutoUnlockMacCompatibilityTests
        PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(
        NAME macos-compatibility
        COMMAND OnePasswordAutoUnlockMacCompatibilityTests
    )

    add_executable(
        OnePasswordAutoUnlockMacNavigationSidebarTests
        tests/navigation_sidebar_macos_tests.mm
        platform/macos/navigation_sidebar_macos.h
        platform/macos/navigation_sidebar_macos.mm
    )
    opa_configure_macos_target(
        OnePasswordAutoUnlockMacNavigationSidebarTests
    )
    target_link_libraries(
        OnePasswordAutoUnlockMacNavigationSidebarTests
        PRIVATE ${APPKIT_FRAMEWORK}
    )
    set_target_properties(
        OnePasswordAutoUnlockMacNavigationSidebarTests
        PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(
        NAME navigation-sidebar-macos
        COMMAND OnePasswordAutoUnlockMacNavigationSidebarTests
    )

    add_executable(
        OnePasswordAutoUnlockMacManagementLayoutTests
        tests/management_layout_macos_tests.cpp
    )
    opa_configure_shared_target(
        OnePasswordAutoUnlockMacManagementLayoutTests
    )
    target_link_libraries(
        OnePasswordAutoUnlockMacManagementLayoutTests
        PRIVATE opa_macos_management_layout
    )
    set_target_properties(
        OnePasswordAutoUnlockMacManagementLayoutTests
        PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(
        NAME management-layout-macos
        COMMAND OnePasswordAutoUnlockMacManagementLayoutTests
    )

    add_executable(
        OnePasswordAutoUnlockMacManagementOperationHostTests
        tests/management_operation_host_macos_tests.mm
    )
    target_include_directories(
        OnePasswordAutoUnlockMacManagementOperationHostTests
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_link_libraries(
        OnePasswordAutoUnlockMacManagementOperationHostTests
        PRIVATE opa_macos_management_operation_host
    )
    target_compile_features(
        OnePasswordAutoUnlockMacManagementOperationHostTests
        PRIVATE cxx_std_23
    )
    set_target_properties(
        OnePasswordAutoUnlockMacManagementOperationHostTests
        PROPERTIES
            CXX_EXTENSIONS OFF
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED YES
            OBJCXX_EXTENSIONS OFF
            OBJCXX_STANDARD 23
            OBJCXX_STANDARD_REQUIRED YES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    target_compile_options(
        OnePasswordAutoUnlockMacManagementOperationHostTests
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
            "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>"
    )
    add_test(
        NAME management-operation-host-macos
        COMMAND OnePasswordAutoUnlockMacManagementOperationHostTests
    )

    add_executable(
        OnePasswordAutoUnlockMacResidentSurfaceTests
        tests/resident_surface_macos_tests.mm
    )
    target_include_directories(
        OnePasswordAutoUnlockMacResidentSurfaceTests
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_link_libraries(
        OnePasswordAutoUnlockMacResidentSurfaceTests
        PRIVATE opa_macos_resident_surface
    )
    target_compile_features(
        OnePasswordAutoUnlockMacResidentSurfaceTests
        PRIVATE cxx_std_23
    )
    set_target_properties(
        OnePasswordAutoUnlockMacResidentSurfaceTests
        PROPERTIES
            CXX_EXTENSIONS OFF
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED YES
            OBJCXX_EXTENSIONS OFF
            OBJCXX_STANDARD 23
            OBJCXX_STANDARD_REQUIRED YES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    target_compile_options(
        OnePasswordAutoUnlockMacResidentSurfaceTests
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
            "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>"
    )
    add_test(
        NAME resident-surface-macos
        COMMAND OnePasswordAutoUnlockMacResidentSurfaceTests
    )

    add_executable(
        OnePasswordAutoUnlockMacSettingsTests
        tests/settings_macos_tests.cpp
    )
    target_include_directories(
        OnePasswordAutoUnlockMacSettingsTests
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_link_libraries(
        OnePasswordAutoUnlockMacSettingsTests
        PRIVATE
            opa_macos_accessibility_authorization
            opa_macos_last_result_store
            opa_macos_settings_store
    )
    target_compile_features(
        OnePasswordAutoUnlockMacSettingsTests
        PRIVATE cxx_std_23
    )
    set_target_properties(
        OnePasswordAutoUnlockMacSettingsTests
        PROPERTIES
            CXX_EXTENSIONS OFF
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED YES
            OBJCXX_EXTENSIONS OFF
            OBJCXX_STANDARD 23
            OBJCXX_STANDARD_REQUIRED YES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    target_compile_options(
        OnePasswordAutoUnlockMacSettingsTests
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
            "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>"
    )
    add_test(
        NAME settings-macos
        COMMAND OnePasswordAutoUnlockMacSettingsTests
    )

    add_library(
        opa_macos_ui_smoke_storage_test_support STATIC
        platform/macos/settings_macos.cpp
        platform/macos/last_result_store_macos.cpp
        platform/macos/ui_smoke_mode_macos.cpp
    )
    opa_configure_macos_target(opa_macos_ui_smoke_storage_test_support)
    target_compile_definitions(
        opa_macos_ui_smoke_storage_test_support
        PRIVATE OPA_ENABLE_UI_SMOKE_TEST_MODE=1
    )
    target_link_libraries(
        opa_macos_ui_smoke_storage_test_support
        PUBLIC
            opa_application
            opa_application_settings_codec
    )

    add_executable(
        OnePasswordAutoUnlockMacUiSmokeStorageTests
        tests/ui_smoke_storage_macos_tests.cpp
    )
    target_include_directories(
        OnePasswordAutoUnlockMacUiSmokeStorageTests
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_link_libraries(
        OnePasswordAutoUnlockMacUiSmokeStorageTests
        PRIVATE opa_macos_ui_smoke_storage_test_support
    )
    target_compile_definitions(
        OnePasswordAutoUnlockMacUiSmokeStorageTests
        PRIVATE OPA_ENABLE_UI_SMOKE_TEST_MODE=1
    )
    target_compile_features(
        OnePasswordAutoUnlockMacUiSmokeStorageTests
        PRIVATE cxx_std_23
    )
    target_compile_options(
        OnePasswordAutoUnlockMacUiSmokeStorageTests
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
    )
    add_test(
        NAME ui-smoke-storage-macos
        COMMAND OnePasswordAutoUnlockMacUiSmokeStorageTests
    )

    add_test(
        NAME swiftui-frontend-contract-macos
        COMMAND
            bash
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/macos_swiftui_frontend_contract_tests.sh"
    )

endif()

message(STATUS "Selected backend: ${OPA_PLATFORM_NAME}")

if(TARGET VaultAutoUnlock)
    install(
        TARGETS VaultAutoUnlock
        RUNTIME DESTINATION .
        BUNDLE DESTINATION .
    )
endif()
