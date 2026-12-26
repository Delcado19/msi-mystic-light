cmake_minimum_required(VERSION 3.21)
project(MsiMysticLightApp VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
if(MSVC)
    # A lost backslash in a string ("\d" for a digit) shipped in R54-R56; a warning in an incremental build log was missed.
    add_compile_options(/we4129)
endif()

# 6.8 is the version local builds and CI use; older ones are not tested (CodeRabbit PR #10: 125 % icons on Qt 6.2).
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Widgets Test Svg Network ShaderTools)
# Qt 6.10+ defines Qt6::GuiPrivate only when it is requested (first Linux build, Qt 6.12). Optional so 6.8, where Gui
# defines the target itself, configures unchanged.
find_package(Qt6 OPTIONAL_COMPONENTS GuiPrivate)
find_package(Threads REQUIRED)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
find_package(hidapi REQUIRED)
get_target_property(QT_CORE_TYPE Qt6::Core TYPE)
if(QT_CORE_TYPE STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "This project requires dynamically linked Qt.")
endif()

add_library(msi_protocol src/protocol/MsiProtocol.cpp)
target_include_directories(msi_protocol PUBLIC src)

if(WIN32)
    set(HID_LOCK_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/hid/HidApiLockWindows.cpp")
else()
    set(HID_LOCK_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/hid/HidApiLockLinux.cpp")
endif()
add_library(msi_hid src/hid/HidApiDevice.cpp ${HID_LOCK_SOURCE})
target_include_directories(msi_hid PUBLIC src)
target_link_libraries(msi_hid PRIVATE hidapi::hidapi)

add_library(lighting_modules src/modules/DeviceProfile.cpp src/modules/ModuleRegistry.cpp
    src/components/ComponentCatalog.cpp src/components/ComponentLibrary.cpp src/discovery/HardwareDiscovery.cpp)
target_include_directories(lighting_modules PUBLIC src)
target_link_libraries(lighting_modules PUBLIC Qt6::Core)

set_target_properties(msi_protocol PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(msi_gen1_module MODULE modules/msi-gen1/MsiModule.cpp)
target_include_directories(msi_gen1_module PRIVATE src)
target_link_libraries(msi_gen1_module PRIVATE Qt6::Core msi_protocol)
set_target_properties(msi_gen1_module PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules")
add_library(peripherals_module MODULE modules/peripherals/PeripheralModule.cpp
    src/protocol/RoccatKoneProtocol.cpp src/protocol/RazerBasiliskProtocol.cpp
    src/protocol/SteelSeriesApex3Protocol.cpp src/protocol/RoccatVulcanProtocol.cpp
    src/protocol/AjazzAk35iV4Protocol.cpp)
target_include_directories(peripherals_module PRIVATE src)
target_link_libraries(peripherals_module PRIVATE Qt6::Core)
set_target_properties(peripherals_module PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules")
add_library(auxiliary_module MODULE modules/auxiliary/AuxiliaryModule.cpp)
target_include_directories(auxiliary_module PRIVATE src)
target_link_libraries(auxiliary_module PRIVATE Qt6::Core)
set_target_properties(auxiliary_module PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules")
add_library(asrock_polychrome_module MODULE modules/asrock-polychrome/AsrockPolychromeModule.cpp
    src/protocol/AsrockPolychromeProtocol.cpp)
target_include_directories(asrock_polychrome_module PRIVATE src)
target_link_libraries(asrock_polychrome_module PRIVATE Qt6::Core)
set_target_properties(asrock_polychrome_module PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules")
add_library(hp_omen_module MODULE modules/hp-omen/HpOmenModule.cpp)
target_include_directories(hp_omen_module PRIVATE src)
target_link_libraries(hp_omen_module PRIVATE Qt6::Core)
set_target_properties(hp_omen_module PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules")

add_library(gigabyte_fusion2_module MODULE modules/gigabyte-fusion2/GigabyteFusion2Module.cpp
    src/protocol/GigabyteFusion2Protocol.cpp)
target_include_directories(gigabyte_fusion2_module PRIVATE src)
target_link_libraries(gigabyte_fusion2_module PRIVATE Qt6::Core)
set_target_properties(gigabyte_fusion2_module PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules")

add_library(msi_mystic185_module MODULE modules/msi-mystic185/MsiMystic185Module.cpp
    src/protocol/MsiMystic185Protocol.cpp)
target_include_directories(msi_mystic185_module PRIVATE src)
target_link_libraries(msi_mystic185_module PRIVATE Qt6::Core)
set_target_properties(msi_mystic185_module PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules")

add_library(asus_aura_usb_module MODULE modules/asus-aura-usb/AsusAuraUsbModule.cpp
    src/protocol/AsusAuraUsbProtocol.cpp)
target_include_directories(asus_aura_usb_module PRIVATE src)
target_link_libraries(asus_aura_usb_module PRIVATE Qt6::Core)
set_target_properties(asus_aura_usb_module PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/modules")

add_library(lighting_backends src/backends/AuxiliaryHardware.cpp src/backends/PawnIoRam.cpp src/backends/AgonLightFx.cpp)
if(WIN32)
    target_sources(lighting_backends PRIVATE src/backends/PawnIoBus.cpp)
else()
    target_sources(lighting_backends PRIVATE src/backends/I2cDevBus.cpp)
endif()
target_include_directories(lighting_backends PUBLIC src)
target_link_libraries(lighting_backends PUBLIC lighting_modules Qt6::Core)
if(WIN32)
    target_link_libraries(lighting_backends PRIVATE setupapi winusb) # AOC AGON Light FX (WinUSB)
endif()
# Every shipped component file is the built-in catalog (plan 2026-11-27 Task 4).
file(GLOB shipped_components CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/components/*.json")
foreach(component IN LISTS shipped_components)
    get_filename_component(component_name "${component}" NAME)
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/$<CONFIG>/components/${component_name}" INPUT "${component}")
endforeach()

file(GLOB peripheral_profiles CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/profiles/*-*.json")
foreach(profile IN LISTS peripheral_profiles)
    # Only the owner profile is generated separately below; other MPG profiles belong in this loop.
    if(profile STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/profiles/msi-mpg-b850-edge-ti-wifi.json")
        continue()
    endif()
    get_filename_component(profile_name "${profile}" NAME)
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/$<CONFIG>/profiles/${profile_name}" INPUT "${profile}")
endforeach()

file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/$<CONFIG>/profiles/msi-mpg-b850-edge-ti-wifi.json"
    INPUT "${CMAKE_CURRENT_SOURCE_DIR}/profiles/msi-mpg-b850-edge-ti-wifi.json")



add_library(lighting_startup src/startup/ConflictProcesses.cpp src/startup/ConflictDialog.cpp src/startup/DeviceConflicts.cpp)
target_include_directories(lighting_startup PUBLIC src)
target_link_libraries(lighting_startup PUBLIC Qt6::Widgets)
if(WIN32)
    target_link_libraries(lighting_startup PRIVATE user32 advapi32 shell32 tdh cfgmgr32)
endif()

add_library(lighting_editor src/editor/HardwareArtwork.cpp src/editor/LegacyHardware.cpp src/editor/HardwarePicker.cpp src/editor/UntestedHardware.cpp src/editor/MissingDeviceAssistant.cpp src/editor/StudioWidgets.cpp src/editor/ColorPicker.cpp src/editor/AppSession.cpp src/editor/ChannelAssignment.cpp src/editor/ChannelEditor.cpp src/editor/ComponentDraft.cpp src/editor/ComponentCanvas.cpp src/editor/ComponentEditorPage.cpp src/editor/EffectRenderer.cpp src/editor/GpuComposer.cpp src/editor/GpuSurface.cpp src/editor/PerformanceReadout.cpp src/editor/LightingDocument.cpp src/editor/LightingCanvas.cpp src/editor/LightingWindow.cpp)
target_include_directories(lighting_editor PUBLIC src)
target_link_libraries(lighting_editor PUBLIC lighting_modules Qt6::Widgets Qt6::Svg)
# The QRhi headers belong to Gui's private API (no binary compatibility between Qt versions). Shaders compile at build time.
target_link_libraries(lighting_editor PRIVATE Qt6::GuiPrivate)
# Compiling effect.frag takes Direct3D 0.7 s when the preview opens (measured 2026-12-01). With the Windows SDK's fxc at hand it
# is done here instead; without it the program still works.
find_program(FXC_EXECUTABLE fxc)
if(FXC_EXECUTABLE)
    set(SHADER_PRECOMPILE PRECOMPILE)
endif()
qt_add_shaders(lighting_editor lighting_shaders PREFIX "/shaders" BASE "assets/shaders" GLSL "150,310 es" HLSL 50 MSL 12 ${SHADER_PRECOMPILE}
    FILES assets/shaders/effect.vert assets/shaders/effect.frag assets/shaders/led.vert assets/shaders/led.frag assets/shaders/light.vert assets/shaders/light.frag)
qt_add_resources(HARDWARE_RESOURCES assets/hardware/hardware.qrc assets/branding/branding.qrc assets/icons/icons.qrc assets/reference/reference.qrc)
target_sources(lighting_editor PRIVATE ${HARDWARE_RESOURCES})

add_library(lighting_output src/output/OutputSession.cpp src/output/OutputScheduler.cpp)
target_include_directories(lighting_output PUBLIC src)
target_link_libraries(lighting_output PUBLIC lighting_editor Threads::Threads)
if(WIN32)
    target_link_libraries(lighting_output PRIVATE cfgmgr32) # HID arrival/removal notifications
endif()

add_library(lighting_output_ui src/output/OutputPanel.cpp src/output/HardwareOutput.cpp)
target_include_directories(lighting_output_ui PUBLIC src)
target_link_libraries(lighting_output_ui PUBLIC lighting_output lighting_startup msi_hid lighting_backends)

add_library(lighting_service src/service/ServiceProtocol.cpp src/service/ServiceServer.cpp src/service/ServiceRuntime.cpp)
target_include_directories(lighting_service PUBLIC src)
target_link_libraries(lighting_service PUBLIC lighting_output_ui Qt6::Network)
if(WIN32)
    target_link_libraries(lighting_service PRIVATE advapi32 shell32 ole32)
endif()
add_executable(lighting_service_host src/service/main.cpp)
set_target_properties(lighting_service_host PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
target_link_libraries(lighting_service_host PRIVATE lighting_service)
if(WIN32)
    target_link_libraries(lighting_service_host PRIVATE advapi32 shell32 ole32)
    add_custom_command(TARGET lighting_service_host POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:lighting_service_host> $<TARGET_FILE_DIR:lighting_service_host>
        COMMAND_EXPAND_LISTS)
endif()
add_dependencies(lighting_service_host msi_gen1_module peripherals_module auxiliary_module asrock_polychrome_module hp_omen_module gigabyte_fusion2_module msi_mystic185_module asus_aura_usb_module)

add_executable(msi_mystic_light src/main.cpp src/service/ServicePanel.cpp)
set_target_properties(msi_mystic_light PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
target_link_libraries(msi_mystic_light PRIVATE Qt6::Widgets lighting_modules msi_hid lighting_startup lighting_editor lighting_output_ui lighting_service)
add_dependencies(msi_mystic_light msi_gen1_module peripherals_module auxiliary_module asrock_polychrome_module hp_omen_module gigabyte_fusion2_module msi_mystic185_module asus_aura_usb_module)
if(WIN32)
    target_sources(msi_mystic_light PRIVATE src/platform/SystemEventsWindows.cpp src/platform/DeviceInventoryWindows.cpp)
    target_link_libraries(msi_mystic_light PRIVATE setupapi) # DeviceInventoryWindows.cpp
else()
    target_sources(msi_mystic_light PRIVATE src/platform/SystemEventsLinux.cpp src/platform/DeviceInventoryLinux.cpp)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # scripts/package_linux.py puts Qt into lib/ beside the program. DT_RPATH instead of the default RUNPATH, because only
    # that is also searched for the libraries of Qt plugins loaded at run time.
    set_target_properties(msi_mystic_light PROPERTIES BUILD_RPATH "$ORIGIN/lib")
    target_link_options(msi_mystic_light PRIVATE -Wl,--disable-new-dtags)
endif()
if(WIN32)
    target_sources(msi_mystic_light PRIVATE src/app.rc)
    # The resource scanner tracks #include only, not ICON files: rebuild app.rc when the icon changes.
    set_source_files_properties(src/app.rc PROPERTIES OBJECT_DEPENDS "${PROJECT_SOURCE_DIR}/assets/branding/lighting-studio.ico")
    # A matching SDK plugin is preferred; the documented source build supplies SDKs without ImageFormats.
    set(WEBP_PLUGIN_HINTS "${Qt6_DIR}/../../../plugins/imageformats")
    if(Qt6_VERSION VERSION_EQUAL "6.8.3")
        list(APPEND WEBP_PLUGIN_HINTS "${PROJECT_SOURCE_DIR}/build/qtimageformats/plugins/imageformats")
    endif()
    find_file(WEBP_PLUGIN_RELEASE qwebp.dll HINTS ${WEBP_PLUGIN_HINTS})
    find_file(WEBP_PLUGIN_DEBUG qwebpd.dll HINTS ${WEBP_PLUGIN_HINTS})
    if(NOT WEBP_PLUGIN_RELEASE OR NOT WEBP_PLUGIN_DEBUG)
        message(FATAL_ERROR "Install matching Qt ImageFormats plugins, or run tools/build-webp.ps1 from a VS developer shell")
    endif()
    set(WEBP_PLUGIN "$<IF:$<CONFIG:Debug>,${WEBP_PLUGIN_DEBUG},${WEBP_PLUGIN_RELEASE}>")
    add_custom_command(TARGET msi_mystic_light POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:msi_mystic_light> $<TARGET_FILE_DIR:msi_mystic_light>
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:msi_mystic_light>/platforms"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Qt6::QWindowsIntegrationPlugin>
            "$<TARGET_FILE_DIR:msi_mystic_light>/platforms"
        COMMAND_EXPAND_LISTS)
    # SVG stylesheet arrows also require an image plugin; linking QtSvg alone does not decode QPixmap assets.
    add_custom_command(TARGET msi_mystic_light POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:msi_mystic_light>/imageformats"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Qt6::QJpegPlugin> $<TARGET_FILE:Qt6::QGifPlugin> $<TARGET_FILE:Qt6::QSvgPlugin> "${WEBP_PLUGIN}"
            "$<TARGET_FILE_DIR:msi_mystic_light>/imageformats"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/third_party/licenses"
            "$<TARGET_FILE_DIR:msi_mystic_light>/third_party/licenses"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/third_party/pawnio"
            "$<TARGET_FILE_DIR:msi_mystic_light>/third_party/pawnio"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md" "${PROJECT_SOURCE_DIR}/LICENSE" "${PROJECT_SOURCE_DIR}/PORTABLE_README.txt"
            "$<TARGET_FILE_DIR:msi_mystic_light>")
endif()

enable_testing()
add_subdirectory(tests)
