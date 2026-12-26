# All tests share one output folder. test_runtime below fills it once; vcpkg's own copy step per executable would race
# with it (CI run 50637374226: "Qt6Core.dll: permission denied" in a parallel build).
set(VCPKG_APPLOCAL_DEPS OFF)

add_executable(test_msi_protocol protocol/test_msi_protocol.cpp)
target_link_libraries(test_msi_protocol PRIVATE msi_protocol Qt6::Test)
add_test(NAME msi_protocol COMMAND test_msi_protocol)
add_executable(test_ajazz_ak35i_v4 protocol/test_ajazz_ak35i_v4.cpp ../src/protocol/AjazzAk35iV4Protocol.cpp)
target_include_directories(test_ajazz_ak35i_v4 PRIVATE ../src)
target_compile_definitions(test_ajazz_ak35i_v4 PRIVATE
    FIXTURE_FILE="${PROJECT_SOURCE_DIR}/docs/hardware-inventory/ajazz-ak35i-v4-rgb-fixtures.json")
target_link_libraries(test_ajazz_ak35i_v4 PRIVATE Qt6::Test)
add_test(NAME ajazz_ak35i_v4_protocol COMMAND test_ajazz_ak35i_v4)
add_executable(test_hid_backend hid/test_hid_backend.cpp ../src/hid/HidApiDevice.cpp ${HID_LOCK_SOURCE})
target_include_directories(test_hid_backend PRIVATE ../src
    "$<TARGET_PROPERTY:hidapi::hidapi,INTERFACE_INCLUDE_DIRECTORIES>")
target_compile_definitions(test_hid_backend PRIVATE HID_API_NO_EXPORT_DEFINE)
target_link_libraries(test_hid_backend PRIVATE Qt6::Test)
add_test(NAME hid_backend COMMAND test_hid_backend lifecycle failedOpen writes reads fakeFailures fakeReads fakeQueuedReads enumeration exactPath reportDescriptor)
add_test(NAME hid_init_failure COMMAND test_hid_backend initializationFailure)
set_tests_properties(hid_init_failure PROPERTIES ENVIRONMENT "HID_TEST_INIT_FAIL=1")
add_library(incompatible_module MODULE modules/IncompatibleModule.cpp)
add_library(missing_interface_module MODULE modules/MissingInterface.cpp)
add_library(virtual_module MODULE modules/VirtualModule.cpp)
foreach(fixture IN ITEMS incompatible_module missing_interface_module virtual_module)
    target_include_directories(${fixture} PRIVATE ../src)
    target_link_libraries(${fixture} PRIVATE Qt6::Core)
endforeach()
add_executable(test_modules modules/test_modules.cpp)
target_include_directories(test_modules PRIVATE .)
target_link_libraries(test_modules PRIVATE lighting_modules Qt6::Test)
target_compile_definitions(test_modules PRIVATE
    SOURCE_PROFILE_DIR="${PROJECT_SOURCE_DIR}/profiles"
    DEPLOYED_PROFILE_DIR="${CMAKE_BINARY_DIR}/$<CONFIG>/profiles"
    TEST_MODULE_PATH="$<TARGET_FILE:msi_gen1_module>"
    TEST_PROFILE_PATH="${PROJECT_SOURCE_DIR}/profiles/msi-mpg-b850-edge-ti-wifi.json"
    INCOMPATIBLE_MODULE_PATH="$<TARGET_FILE:incompatible_module>"
    VIRTUAL_MODULE_PATH="$<TARGET_FILE:virtual_module>"
    MISSING_INTERFACE_PATH="$<TARGET_FILE:missing_interface_module>")
add_dependencies(test_modules msi_gen1_module incompatible_module missing_interface_module virtual_module)
add_test(NAME driver_modules COMMAND test_modules)
add_test(NAME app_scaffold COMMAND msi_mystic_light --inspect)
add_test(NAME app_invalid_module_directory COMMAND msi_mystic_light --inspect --module-dir "${CMAKE_BINARY_DIR}/nonexistent-modules")
set_tests_properties(app_invalid_module_directory PROPERTIES WILL_FAIL TRUE)
# Tests explicitly use the SDK offscreen plugin; app deployment includes only the native Windows plugin.
set_tests_properties(app_scaffold app_invalid_module_directory PROPERTIES
    TIMEOUT 15
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>;QT_FORCE_STDERR_LOGGING=1")

add_executable(test_asrock_polychrome modules/test_asrock_polychrome.cpp)
target_include_directories(test_asrock_polychrome PRIVATE .)
target_link_libraries(test_asrock_polychrome PRIVATE lighting_modules Qt6::Test)
target_compile_definitions(test_asrock_polychrome PRIVATE
    TEST_MODULE_PATH="$<TARGET_FILE:asrock_polychrome_module>"
    TEST_PROFILE_PATH="${PROJECT_SOURCE_DIR}/profiles/asrock-polychrome-01a2.json")
add_dependencies(test_asrock_polychrome asrock_polychrome_module)
add_test(NAME asrock_polychrome COMMAND test_asrock_polychrome)

add_executable(test_hp_omen modules/test_hp_omen.cpp)
target_include_directories(test_hp_omen PRIVATE .)
target_link_libraries(test_hp_omen PRIVATE lighting_modules Qt6::Test)
target_compile_definitions(test_hp_omen PRIVATE
    TEST_MODULE_PATH="$<TARGET_FILE:hp_omen_module>"
    TEST_PROFILE_PATH="${PROJECT_SOURCE_DIR}/profiles/hp-omen-30l.json")
add_dependencies(test_hp_omen hp_omen_module)
add_test(NAME hp_omen COMMAND test_hp_omen)

add_executable(test_gigabyte_fusion2 modules/test_gigabyte_fusion2.cpp)
target_include_directories(test_gigabyte_fusion2 PRIVATE .)
target_link_libraries(test_gigabyte_fusion2 PRIVATE lighting_output Qt6::Test)
target_compile_definitions(test_gigabyte_fusion2 PRIVATE
    TEST_MODULE_PATH="$<TARGET_FILE:gigabyte_fusion2_module>"
    PROFILE_DIRECTORY="${PROJECT_SOURCE_DIR}/profiles")
add_dependencies(test_gigabyte_fusion2 gigabyte_fusion2_module)
add_test(NAME gigabyte_fusion2 COMMAND test_gigabyte_fusion2 -o -,txt)
set_tests_properties(gigabyte_fusion2 PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")

add_executable(test_msi_mystic185 modules/test_msi_mystic185.cpp)
target_include_directories(test_msi_mystic185 PRIVATE .)
target_link_libraries(test_msi_mystic185 PRIVATE lighting_output Qt6::Test)
target_compile_definitions(test_msi_mystic185 PRIVATE
    TEST_MODULE_PATH="$<TARGET_FILE:msi_mystic185_module>"
    PROFILE_DIRECTORY="${PROJECT_SOURCE_DIR}/profiles")
add_dependencies(test_msi_mystic185 msi_mystic185_module)
add_test(NAME msi_mystic185 COMMAND test_msi_mystic185 -o -,txt)
set_tests_properties(msi_mystic185 PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")

add_executable(test_asus_aura_usb modules/test_asus_aura_usb.cpp)
target_include_directories(test_asus_aura_usb PRIVATE .)
target_link_libraries(test_asus_aura_usb PRIVATE lighting_output Qt6::Test)
target_compile_definitions(test_asus_aura_usb PRIVATE
    TEST_MODULE_PATH="$<TARGET_FILE:asus_aura_usb_module>"
    PROFILE_DIRECTORY="${PROJECT_SOURCE_DIR}/profiles")
add_dependencies(test_asus_aura_usb asus_aura_usb_module)
add_test(NAME asus_aura_usb COMMAND test_asus_aura_usb -o -,txt)
set_tests_properties(asus_aura_usb PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")

add_executable(test_components components/test_components.cpp)
target_link_libraries(test_components PRIVATE lighting_modules Qt6::Test)
target_compile_definitions(test_components PRIVATE TEST_COMPONENT_DIR="${PROJECT_SOURCE_DIR}/components")
add_test(NAME components COMMAND test_components)
add_test(NAME app_invalid_component_directory COMMAND msi_mystic_light --inspect --component-dir "${CMAKE_BINARY_DIR}/nonexistent-components")
set_tests_properties(app_invalid_component_directory PROPERTIES WILL_FAIL TRUE TIMEOUT 15
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>;QT_FORCE_STDERR_LOGGING=1")

add_executable(test_startup startup/test_startup.cpp)
target_link_libraries(test_startup PRIVATE lighting_startup Qt6::Test)
add_test(NAME startup_conflicts COMMAND test_startup)
# Includes the real 30-second administrator-stop verification deadline with fake service I/O.
set_tests_properties(startup_conflicts PROPERTIES TIMEOUT 75
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>;QT_FORCE_STDERR_LOGGING=1")

add_executable(test_editor editor/test_editor.cpp)
target_link_libraries(test_editor PRIVATE lighting_editor Qt6::Test)
target_compile_definitions(test_editor PRIVATE TEST_COMPONENT_DIR="${PROJECT_SOURCE_DIR}/components" TEST_ARTIFACT_DIR="${CMAKE_BINARY_DIR}/editor-artifacts")
add_test(NAME lighting_editor COMMAND test_editor)
# Debug raster/particle rendering is substantially slower than the optimized build.
# Procedural controls, live gestures and galleries exceed the former 60s Release / 240s Debug budgets.
# GitHub Actions' windows-latest runner (shared vCPUs, no GPU) is also noisy:
# the same commit finished this test in 121s in one run but had not reached the
# same point after 240s in another (the point it stalled at moved between runs,
# ruling out a fixed hang). QTRY_VERIFY/QTest::qWait-driven cases scale with real
# wall-clock host contention, not just code speed. Budget 480s of margin for it.
set_tests_properties(lighting_editor PROPERTIES TIMEOUT "$<IF:$<CONFIG:Debug>,1200,480>"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>;QT_FORCE_STDERR_LOGGING=1")

# Offscreen Qt has no Windows font engine; use real fonts instead of oversized placeholder glyphs.
if(WIN32 AND EXISTS "$ENV{WINDIR}/Fonts")
    set_property(TEST lighting_editor APPEND PROPERTY ENVIRONMENT "QT_QPA_FONTDIR=$ENV{WINDIR}/Fonts")
endif()

add_executable(test_gpu_preview editor/test_gpu_preview.cpp)
target_link_libraries(test_gpu_preview PRIVATE lighting_editor Qt6::GuiPrivate Qt6::Test)
target_compile_definitions(test_gpu_preview PRIVATE TEST_COMPONENT_DIR="${PROJECT_SOURCE_DIR}/components")
add_test(NAME gpu_preview COMMAND test_gpu_preview)
set_tests_properties(gpu_preview PROPERTIES TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>;QT_FORCE_STDERR_LOGGING=1")

add_executable(test_output output/test_output.cpp)
add_executable(test_scheduler output/test_scheduler.cpp)
foreach(output_test IN ITEMS test_output test_scheduler)
    target_link_libraries(${output_test} PRIVATE lighting_output msi_protocol Qt6::Test)
    target_compile_definitions(${output_test} PRIVATE
        TEST_MODULE_PATH="$<TARGET_FILE:msi_gen1_module>"
        TEST_PROFILE_PATH="${PROJECT_SOURCE_DIR}/profiles/msi-mpg-b850-edge-ti-wifi.json")
    add_dependencies(${output_test} msi_gen1_module)
endforeach()
add_test(NAME output_session COMMAND test_output)
add_test(NAME output_scheduler COMMAND test_scheduler)
set_tests_properties(output_session output_scheduler PROPERTIES TIMEOUT 30)

add_executable(test_output_ui output/test_output_ui.cpp)
target_link_libraries(test_output_ui PRIVATE lighting_output_ui msi_protocol Qt6::Test)
target_compile_definitions(test_output_ui PRIVATE
    TEST_MODULE_PATH="$<TARGET_FILE:msi_gen1_module>"
    TEST_PROFILE_PATH="${PROJECT_SOURCE_DIR}/profiles/msi-mpg-b850-edge-ti-wifi.json"
    TEST_ARTIFACT_DIR="${CMAKE_BINARY_DIR}/editor-artifacts")
add_dependencies(test_output_ui msi_gen1_module)
add_test(NAME output_ui COMMAND test_output_ui)
set_tests_properties(output_ui PROPERTIES TIMEOUT 30
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>;QT_FORCE_STDERR_LOGGING=1")

if(WIN32)
    add_custom_command(TARGET test_editor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:test_editor>/imageformats"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Qt6::QJpegPlugin> $<TARGET_FILE:Qt6::QGifPlugin> $<TARGET_FILE:Qt6::QSvgPlugin> "${WEBP_PLUGIN}"
            "$<TARGET_FILE_DIR:test_editor>/imageformats")
endif()

if(WIN32)
    add_test(NAME hidapi_runtime_deployment COMMAND ${CMAKE_COMMAND}
        "-DAPP_DLL=$<TARGET_FILE_DIR:msi_mystic_light>/hidapi.dll"
        "-DTEST_DLL=$<TARGET_FILE_DIR:test_output_ui>/hidapi.dll"
        "-DSOURCE_DLL=${HIDAPI_RUNTIME_DLL}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_hidapi_runtime.cmake")
endif()

add_executable(test_peripherals output/test_peripherals.cpp ../src/protocol/AjazzAk35iV4Protocol.cpp)
target_link_libraries(test_peripherals PRIVATE lighting_output_ui Qt6::Test)
target_compile_definitions(test_peripherals PRIVATE
    PERIPHERAL_MODULE_PATH="$<TARGET_FILE:peripherals_module>"
    PROFILE_DIRECTORY="${PROJECT_SOURCE_DIR}/profiles"
    COMPONENT_DIRECTORY="${PROJECT_SOURCE_DIR}/components"
    AJAZZ_FIXTURE_FILE="${PROJECT_SOURCE_DIR}/docs/hardware-inventory/ajazz-ak35i-v4-rgb-fixtures.json")
add_dependencies(test_peripherals peripherals_module)
add_test(NAME peripheral_reports COMMAND test_peripherals)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(test_i2c_bus output/test_i2c_bus.cpp)
    target_link_libraries(test_i2c_bus PRIVATE lighting_backends Qt6::Test)
    add_test(NAME i2c_bus COMMAND test_i2c_bus)
    add_executable(test_linux_system startup/test_linux_system.cpp ../src/platform/SystemEventsLinux.cpp ../src/platform/DeviceInventoryLinux.cpp)
    target_include_directories(test_linux_system PRIVATE ../src)
    target_link_libraries(test_linux_system PRIVATE msi_hid Qt6::Test)
    add_test(NAME linux_system COMMAND test_linux_system)
endif()
if(WIN32)
    add_executable(test_device_inventory startup/test_device_inventory.cpp ../src/platform/DeviceInventoryWindows.cpp)
    target_include_directories(test_device_inventory PRIVATE ../src)
    target_link_libraries(test_device_inventory PRIVATE setupapi Qt6::Test)
    add_test(NAME device_inventory COMMAND test_device_inventory)
endif()
add_executable(test_auxiliary output/test_auxiliary.cpp)
target_link_libraries(test_auxiliary PRIVATE lighting_output_ui lighting_backends Qt6::Test)
target_compile_definitions(test_auxiliary PRIVATE AUX_MODULE_PATH="$<TARGET_FILE:auxiliary_module>"
    MSI_MODULE_PATH="$<TARGET_FILE:msi_gen1_module>" PROFILE_DIR="${PROJECT_SOURCE_DIR}/profiles")
add_dependencies(test_auxiliary auxiliary_module msi_gen1_module)
add_test(NAME auxiliary_lighting COMMAND test_auxiliary -o -,txt)
find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME release_artifact_checks COMMAND "${Python3_EXECUTABLE}"
        -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}/docs" -v)
endif()

add_executable(test_service service/test_service.cpp ../src/service/ServicePanel.cpp)
target_link_libraries(test_service PRIVATE lighting_service Qt6::Test)
target_compile_definitions(test_service PRIVATE
    TEST_MODULE_PATH="$<TARGET_FILE:msi_gen1_module>"
    TEST_PROFILE_PATH="${PROJECT_SOURCE_DIR}/profiles/msi-mpg-b850-edge-ti-wifi.json"
    SERVICE_HOST_PATH="$<TARGET_FILE:lighting_service_host>"
    TEST_SERVICE_ARTIFACT_DIR="${CMAKE_BINARY_DIR}/service-artifacts")
add_dependencies(test_service lighting_service_host msi_gen1_module)
add_test(NAME windows_service_contract COMMAND test_service)
# Mostly real retry delays: 74 s on an idle ThinkPad T570, 78 s under load (2026-12-23).
set_tests_properties(windows_service_contract PROPERTIES TIMEOUT 150
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>;QT_FORCE_STDERR_LOGGING=1")

if(WIN32)
    add_test(NAME service_installer_plan COMMAND powershell.exe -NoProfile -ExecutionPolicy Bypass
        -File "${CMAKE_CURRENT_SOURCE_DIR}/service/test_installer.ps1"
        -Installer "${PROJECT_SOURCE_DIR}/installer/Install-LightingStudio.ps1"
        -Runtime "$<TARGET_FILE_DIR:msi_mystic_light>")
    set_tests_properties(service_installer_plan PROPERTIES TIMEOUT 30)
endif()

# Let GUI tests start directly as well as through ctest (see tests/OffscreenTestPlatform.h).
foreach(gui_test IN ITEMS test_editor test_gpu_preview test_output_ui test_service test_startup)
    target_compile_definitions(${gui_test} PRIVATE TEST_QPA_PLUGIN_DIR="$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>")
endforeach()

if(WIN32)
    # Test executables must run without inheriting a Qt SDK PATH from the shell. One target copies the DLLs before
    # any test is linked, so no two parallel build steps write the same file. A new Qt module used by a test goes here.
    set(test_runtime_dir "$<TARGET_FILE_DIR:test_editor>")
    add_custom_target(test_runtime
        COMMAND ${CMAKE_COMMAND} -E make_directory "${test_runtime_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Qt6::Core> $<TARGET_FILE:Qt6::Gui> $<TARGET_FILE:Qt6::Widgets>
            $<TARGET_FILE:Qt6::Svg> $<TARGET_FILE:Qt6::Network> $<TARGET_FILE:Qt6::Test> $<TARGET_FILE:hidapi::hidapi> "${test_runtime_dir}"
        VERBATIM)
    get_property(test_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    list(FILTER test_targets INCLUDE REGEX "^test_")
    list(REMOVE_ITEM test_targets test_runtime)
    foreach(test_target IN LISTS test_targets)
        add_dependencies(${test_target} test_runtime)
    endforeach()
endif()
