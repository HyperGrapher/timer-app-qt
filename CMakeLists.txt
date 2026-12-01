cmake_minimum_required(VERSION 3.21)

project(TimerTool VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(TIMERTOOL_BUILD_TESTS "Build the unit tests" ON)

# Qt 6.8 is the supported target (CI and releases). 6.4 is the oldest version the code
# still builds with, which keeps it testable on stock Ubuntu 24.04 packages.
find_package(Qt6 6.4 REQUIRED COMPONENTS Gui Widgets Qml Quick QuickControls2 ShaderTools Network Sql)

qt_standard_project_setup()

if(WIN32)
    enable_language(RC)
endif()

# Audio playback (miniaudio is a vendored single header, public domain / MIT-0).
find_package(Threads REQUIRED)
add_library(timertool_audio STATIC src/audio/AudioPlayer.h src/audio/AudioPlayer.cpp)
target_include_directories(timertool_audio PUBLIC src)
target_include_directories(timertool_audio SYSTEM PRIVATE third_party/miniaudio)
target_link_libraries(timertool_audio PUBLIC Qt6::Core PRIVATE Threads::Threads ${CMAKE_DL_LIBS})

# Logic with no GUI dependency; linked by the app and by the unit tests.
add_library(timertool_core STATIC
    src/core/Domain.h
    src/core/Recurrence.h src/core/Recurrence.cpp
    src/core/Scheduler.h src/core/Scheduler.cpp
    src/core/Store.h src/core/Store.cpp
    src/core/Validation.h src/core/Validation.cpp
)
target_include_directories(timertool_core PUBLIC src)
target_link_libraries(timertool_core PUBLIC Qt6::Core Qt6::Sql)

qt_add_executable(TimerTool WIN32
    src/main.cpp
)

set(TIMERTOOL_CPP_SOURCES
    src/app/AlarmModel.h src/app/AlarmModel.cpp
    src/app/AmbientClock.h src/app/AmbientClock.cpp
    src/app/AppSettings.h src/app/AppSettings.cpp
    src/app/CommandDraft.h
    src/app/CompletionController.h src/app/CompletionController.cpp
    src/app/FrameStats.h src/app/FrameStats.cpp
    src/app/SettingsController.h src/app/SettingsController.cpp
    src/app/SingleInstance.h src/app/SingleInstance.cpp
    src/app/SoundService.h src/app/SoundService.cpp
    src/app/StopwatchController.h src/app/StopwatchController.cpp
    src/app/TimerModel.h src/app/TimerModel.cpp
    src/app/TrayController.h src/app/TrayController.cpp
    src/app/WindowChrome.h src/app/WindowChrome.cpp
    src/platform/PlatformWindow.h
)

list(APPEND TIMERTOOL_CPP_SOURCES
    src/platform/AutoStart.h
    src/platform/CrashLog.h
    src/platform/CommandLauncher.h
    src/platform/SystemEvents.h
)
if(WIN32)
    list(APPEND TIMERTOOL_CPP_SOURCES
        src/platform/AutoStartWin.cpp
        src/platform/CommandLauncherWin.cpp
        src/platform/CrashLogWin.cpp
        src/platform/PlatformWindowWin.cpp
        src/platform/SystemEventsWin.cpp
    )
else()
    list(APPEND TIMERTOOL_CPP_SOURCES
        src/platform/AutoStartGeneric.cpp
        src/platform/CommandLauncherGeneric.cpp
        src/platform/CrashLogGeneric.cpp
        src/platform/PlatformWindowGeneric.cpp
        src/platform/SystemEventsGeneric.cpp
    )
endif()

set(TIMERTOOL_SINGLETONS
    src/qml/theme/Theme.qml
    src/qml/theme/Motion.qml
    src/qml/theme/Palettes.qml
    src/qml/theme/Icons.qml
)

set(TIMERTOOL_QML_FILES
    src/qml/Main.qml
    ${TIMERTOOL_SINGLETONS}
    src/qml/shell/TitleBar.qml
    src/qml/shell/WindowButton.qml
    src/qml/navigation/BottomNav.qml
    src/qml/navigation/LiquidIndicator.qml
    src/qml/pages/PageBase.qml
    src/qml/pages/PageHeader.qml
    src/qml/pages/PageHost.qml
    src/qml/pages/AlarmPage.qml
    src/qml/pages/SettingsPage.qml
    src/qml/pages/SlidePane.qml
    src/qml/pages/EditorPane.qml
    src/qml/pages/StopwatchPage.qml
    src/qml/pages/TimerPage.qml
    src/qml/controls/AlarmCard.qml
    src/qml/controls/CommandSection.qml
    src/qml/controls/ConfirmSheet.qml
    src/qml/controls/FormLabel.qml
    src/qml/controls/GlassCard.qml
    src/qml/controls/GlassField.qml
    src/qml/controls/GlassPanel.qml
    src/qml/controls/Icon.qml
    src/qml/controls/IconButton.qml
    src/qml/controls/PerformanceOverlay.qml
    src/qml/controls/PathField.qml
    src/qml/controls/PrimaryButton.qml
    src/qml/controls/ProgressRing.qml
    src/qml/controls/SecondaryButton.qml
    src/qml/controls/SegmentedControl.qml
    src/qml/controls/SettingRow.qml
    src/qml/controls/SoundRow.qml
    src/qml/controls/StatusCard.qml
    src/qml/controls/StyledSlider.qml
    src/qml/controls/TimeField.qml
    src/qml/controls/TimerCard.qml
    src/qml/controls/ToggleSwitch.qml
    src/qml/controls/WarningBand.qml
    src/qml/controls/WeekdayChips.qml
    src/qml/effects/AuroraBackground.qml
    src/qml/effects/SoftShadow.qml
    src/qml/CompletionWindow.qml
    src/qml/DemoTour.qml
)

set_source_files_properties(${TIMERTOOL_SINGLETONS} PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# The folders under src/qml only organize the sources. Aliasing every file to the module
# root keeps all types in one directory, so they see each other without extra imports.
foreach(qml_file IN LISTS TIMERTOOL_QML_FILES)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()

qt_add_qml_module(TimerTool
    URI TimerTool
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    # Keeps the module folder from colliding with the executable of the same name.
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/TimerTool
    SOURCES ${TIMERTOOL_CPP_SOURCES}
    QML_FILES ${TIMERTOOL_QML_FILES}
)

qt_add_shaders(TimerTool "timertool_shaders"
    PREFIX "/shaders"
    BASE src/shaders
    FILES
        src/shaders/aurora.frag
        src/shaders/glass.frag
        src/shaders/ring.frag
        src/shaders/softrect.frag
)

qt_add_resources(TimerTool "timertool_fonts"
    PREFIX "/fonts"
    BASE resources/fonts
    FILES
        resources/fonts/Inter-Regular.ttf
        resources/fonts/Inter-Medium.ttf
        resources/fonts/Inter-SemiBold.ttf
        resources/fonts/Inter-Bold.ttf
        resources/fonts/Phosphor.ttf
        resources/fonts/Phosphor-Fill.ttf
)

target_include_directories(TimerTool PRIVATE src src/app)
target_compile_definitions(TimerTool PRIVATE PROJECT_VERSION_STRING="${PROJECT_VERSION}")

target_link_libraries(TimerTool
    PRIVATE
        timertool_core
        timertool_audio
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
)

qt_add_resources(TimerTool "timertool_icons"
    PREFIX "/icons"
    BASE resources
    FILES resources/app_icon.png
)

if(WIN32)
    target_sources(TimerTool PRIVATE resources/app.rc)
    target_link_libraries(TimerTool PRIVATE dwmapi)
endif()

if(TIMERTOOL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
