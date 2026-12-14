cmake_minimum_required(VERSION 3.16)

project(Feroxills VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS QuickControls2 Quick Test SerialPort)

qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable (FeroxillsTests
        test/FSettingsTest.cpp
        src/core/FSettings.cpp
)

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

target_link_libraries(FeroxillsTests
        PRIVATE Qt6::Test Qt6::Core
)

include(GNUInstallDirs)
install(TARGETS appFeroxills
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

add_test(NAME FeroxillsTests COMMAND FeroxillsTests)

qt_add_executable(SampleBlockTest test/core/SampleBlockTest.cpp)
target_link_libraries(SampleBlockTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME SampleBlockTest COMMAND SampleBlockTest)

qt_add_executable(FBufferTest test/core/FBufferTest.cpp)
target_link_libraries(FBufferTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME FBufferTest COMMAND FBufferTest)

qt_add_executable(TimeBaseTest test/core/TimeBaseTest.cpp)
target_link_libraries(TimeBaseTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME TimeBaseTest COMMAND TimeBaseTest)

qt_add_executable(SamplesAnalyserTest
        test/core/SamplesAnalyserTest.cpp
        src/core/analyser/SamplesAnalyser.cpp)
target_include_directories(SamplesAnalyserTest PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(SamplesAnalyserTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME SamplesAnalyserTest COMMAND SamplesAnalyserTest)

qt_add_executable(FViewModelTest
        test/ui/FViewModelTest.cpp
        src/ui/FViewModel.cpp
        src/core/FSettings.cpp)
target_include_directories(FViewModelTest PRIVATE ${CMAKE_SOURCE_DIR})
# Mirror the Qt modules that FeroxillsTests already links (it builds FSettings.cpp too)
target_link_libraries(FViewModelTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME FViewModelTest COMMAND FViewModelTest)

qt_add_executable(FSettingsLimitsTest
        test/core/FSettingsLimitsTest.cpp
        src/core/FSettings.cpp)
target_include_directories(FSettingsLimitsTest PRIVATE ${CMAKE_SOURCE_DIR})
# Same Qt modules as FeroxillsTests / FViewModelTest
target_link_libraries(FSettingsLimitsTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME FSettingsLimitsTest COMMAND FSettingsLimitsTest)

qt_add_executable(AutoModeTest
        test/core/AutoModeTest.cpp
        src/core/display/Auto.cpp
        src/core/analyser/SamplesAnalyser.cpp)
target_include_directories(AutoModeTest PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(AutoModeTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME AutoModeTest COMMAND AutoModeTest)

qt_add_executable(TriggerModeTest
        test/core/TriggerModeTest.cpp
        src/core/display/Trigger.cpp
        src/core/analyser/SamplesAnalyser.cpp)
target_include_directories(TriggerModeTest PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(TriggerModeTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME TriggerModeTest COMMAND TriggerModeTest)

qt_add_executable(ProcessingChainTest test/core/ProcessingChainTest.cpp)
target_include_directories(ProcessingChainTest PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(ProcessingChainTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME ProcessingChainTest COMMAND ProcessingChainTest)

qt_add_executable(MovingAverageStageTest test/core/MovingAverageStageTest.cpp)
target_include_directories(MovingAverageStageTest PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(MovingAverageStageTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME MovingAverageStageTest COMMAND MovingAverageStageTest)

qt_add_executable(DecimateStageTest test/core/DecimateStageTest.cpp)
target_include_directories(DecimateStageTest PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(DecimateStageTest PRIVATE Qt6::Test Qt6::Core)
add_test(NAME DecimateStageTest COMMAND DecimateStageTest)