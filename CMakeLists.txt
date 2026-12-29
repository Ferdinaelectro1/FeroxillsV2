cmake_minimum_required(VERSION 3.16)

project(Feroxills VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS QuickControls2 Quick Test SerialPort)

qt_standard_project_setup(REQUIRES 6.5)

# Without this, add_test() registers nothing and `ctest` reports "No tests were found".
enable_testing()

# feroxills_add_test(<name> SOURCES <files...> [LIBS <libraries...>])
# One executable per test class (each QtTest class has its own main()), registered with CTest.
# Test sources include project headers as "src/...", hence the include directory.
function(feroxills_add_test name)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBS" ${ARGN})
    qt_add_executable(${name} ${ARG_SOURCES})
    target_include_directories(${name} PRIVATE ${CMAKE_SOURCE_DIR})
    target_link_libraries(${name} PRIVATE Qt6::Test Qt6::Core ${ARG_LIBS})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

feroxills_add_test(FeroxillsTests SOURCES test/FSettingsTest.cpp src/core/FSettings.cpp)

qt_add_executable(appFeroxills
    src/main.cpp
    src/core/FBuffer.cpp
    src/core/FBuffer.h
        src/Backend.cpp
        src/Backend.h
        src/core/display/IDisplayMode.h
        src/core/display/Continu.cpp
        src/core/display/Continu.h
        src/core/display/Trigger.cpp
        src/core/display/Trigger.h
        src/core/display/Auto.cpp
        src/core/display/Auto.h
        src/ui/DisplayModeEnum.h
        src/ui/DisplayContext.h
        src/core/analyser/SamplesAnalyser.cpp
        src/core/analyser/SamplesAnalyser.h
        src/core/debug/debug.cpp
        src/core/debug/debug.h
        src/io/ISampleProvider.h
        src/core/FSettings.cpp
        src/core/FSettings.h
        src/core/FConstantes.h
        src/ui/FViewModel.h
        src/ui/FViewModel.cpp
        src/io/ProviderSettings.h
        src/io/ProviderSourceController.cpp
        src/io/ProviderSourceController.h
        src/io/ProviderType.h
        src/io/Factory.h
        src/io/SoftwareProvider.cpp
        src/io/SoftwareProvider.h
        src/core/SignalType.h
        src/io/SerialProvider.cpp
        src/io/SerialProvider.h
        src/io/SerialPortUtils.h
        src/core/SampleBlock.h
        src/core/TimeBase.h
        src/core/processing/IProcessingStage.h
        src/core/processing/ProcessingChain.h
        src/core/processing/MovingAverageStage.h
        src/core/processing/DecimateStage.h
        src/core/processing/RustStage.h
        src/core/ContinuityTracker.h
        src/core/ChannelBuffer.h
        src/core/ChannelPipeline.h
        src/core/ChannelHub.h
)

qt_add_qml_module(appFeroxills
    URI Feroxills
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        SOURCES src/core/FBuffer.h
        QML_FILES
        QML_FILES
        QML_FILES qml/FerroGridPannel.qml
        QML_FILES qml/FerroHeaderPannel.qml
        QML_FILES qml/FerroRightPannel.qml
        QML_FILES qml/FerroFooterPannel.qml
        QML_FILES qml/FerroMenuBar.qml
        QML_FILES qml/SoftwareRightPanel.qml
        QML_FILES qml/SerialRightPanel.qml
        QML_FILES qml/components/FerroSlider.qml
        QML_FILES qml/components/FerroOneValuePopup.qml
        QML_FILES qml/components/FerroScaleCanva.qml
        QML_FILES qml/components/FerroTriggerTypePopup.qml
        QML_FILES qml/components/FAutoSizeText.qml
        QML_FILES qml/components/FerroListView.qml
        QML_FILES qml/components/FerroMenuItem.qml
        RESOURCES
           qml/font/SAKUNA.ttf
           qml/font/Paper_Scratch.otf
           qml/font/SPORT_GAME_PERSONAL_USE_ONLY!.ttf
           QML_FILES qml/FerroComboxMenu.qml
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appFeroxills PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appFeroxills
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appFeroxills
    PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::SerialPort
)

include(GNUInstallDirs)
install(TARGETS appFeroxills
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# If cargo is found, activate the cargo building.
find_program(CARGO_EXECUTABLE cargo)
if(CARGO_EXECUTABLE)
    set(_fx_rust_default ON)
else()
    set(_fx_rust_default OFF)
endif()
option(FEROXILLS_WITH_RUST "Build the Rust DSP library and its C++ bindings" ${_fx_rust_default})

if(FEROXILLS_WITH_RUST)
    if(NOT CARGO_EXECUTABLE)
        message(FATAL_ERROR "FEROXILLS_WITH_RUST is ON but cargo was not found")
    endif()
    set(FX_RUST_DIR ${CMAKE_SOURCE_DIR}/rust/feroxills_dsp)
    set(FX_RUST_TARGET_DIR ${CMAKE_BINARY_DIR}/rust)
    set(FX_RUST_LIB ${FX_RUST_TARGET_DIR}/release/${CMAKE_STATIC_LIBRARY_PREFIX}feroxills_dsp${CMAKE_STATIC_LIBRARY_SUFFIX})

    file(GLOB_RECURSE FX_RUST_SOURCES CONFIGURE_DEPENDS ${FX_RUST_DIR}/src/*.rs)
    add_custom_command(
            OUTPUT ${FX_RUST_LIB}
            COMMAND ${CMAKE_COMMAND} -E env CARGO_TARGET_DIR=${FX_RUST_TARGET_DIR}
            ${CARGO_EXECUTABLE} build --release --manifest-path ${FX_RUST_DIR}/Cargo.toml
            DEPENDS ${FX_RUST_DIR}/Cargo.toml ${FX_RUST_SOURCES}
            COMMENT "Building the Rust DSP library"
            VERBATIM)
    add_custom_target(feroxills_dsp_build DEPENDS ${FX_RUST_LIB})

    add_library(feroxills_dsp STATIC IMPORTED GLOBAL)
    set_target_properties(feroxills_dsp PROPERTIES
            IMPORTED_LOCATION ${FX_RUST_LIB}
            INTERFACE_INCLUDE_DIRECTORIES ${FX_RUST_DIR}/include)
    add_dependencies(feroxills_dsp feroxills_dsp_build)

    # System libraries the Rust standard library needs (output of
    # `cargo rustc --release -- --print native-static-libs`). Linux values; adapt per platform.
    if(UNIX AND NOT APPLE)
        target_link_libraries(feroxills_dsp INTERFACE gcc_s util rt pthread m dl c)
    elseif(APPLE)
        target_link_libraries(feroxills_dsp INTERFACE System)
    endif()

    feroxills_add_test(RustMovingAverageStageTest
            SOURCES test/core/RustMovingAverageStageTest.cpp
            LIBS feroxills_dsp)
endif()

# ---- Tests ----------------------------------------------------------------------------
# Tests of code that needs other .cpp files list them in SOURCES.
feroxills_add_test(FBufferTest SOURCES test/core/FBufferTest.cpp)
feroxills_add_test(SamplesAnalyserTest
        SOURCES test/core/SamplesAnalyserTest.cpp src/core/analyser/SamplesAnalyser.cpp)
feroxills_add_test(FViewModelTest
        SOURCES test/ui/FViewModelTest.cpp src/ui/FViewModel.cpp src/core/FSettings.cpp)
feroxills_add_test(FSettingsLimitsTest
        SOURCES test/core/FSettingsLimitsTest.cpp src/core/FSettings.cpp)
feroxills_add_test(AutoModeTest
        SOURCES test/core/AutoModeTest.cpp src/core/display/Auto.cpp src/core/analyser/SamplesAnalyser.cpp)
feroxills_add_test(TriggerModeTest
        SOURCES test/core/TriggerModeTest.cpp src/core/display/Trigger.cpp src/core/analyser/SamplesAnalyser.cpp)
feroxills_add_test(ContinuModeTest
        SOURCES test/core/ContinuModeTest.cpp src/core/display/Continu.cpp)

# Header-only code: the test file is the only source.
foreach(t SampleBlockTest TimeBaseTest ProcessingChainTest MovingAverageStageTest DecimateStageTest
          ContinuityTrackerTest ChannelBufferTest ChannelPipelineTest ChannelHubTest)
    feroxills_add_test(${t} SOURCES test/core/${t}.cpp)
endforeach()
