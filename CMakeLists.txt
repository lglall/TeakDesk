cmake_minimum_required(VERSION 3.24)

project(TeakDesk VERSION 0.1.0 LANGUAGES CXX)

if(APPLE)
    enable_language(OBJCXX)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 12.0 CACHE STRING "Minimum macOS version" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 模块按 Sprint 逐步启用：Sprint 2 加 Svg，Sprint 4 加 LinguistTools
find_package(Qt6 6.12 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    Widgets
    Network
)

qt_standard_project_setup(REQUIRES 6.12)

qt_add_executable(TeakDesk
    src/main.cpp
)

set_target_properties(TeakDesk PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_GUI_IDENTIFIER com.teakdesk.TeakDesk
    MACOSX_BUNDLE_BUNDLE_NAME TeakDesk
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
)

qt_add_qml_module(TeakDesk
    URI TeakDesk
    VERSION 1.0
    QML_FILES
        src/ui/MainWindow.qml
)

target_link_libraries(TeakDesk PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Widgets
    Qt6::Network
)

if(WIN32)
    target_link_libraries(TeakDesk PRIVATE user32 dwmapi)
elseif(APPLE)
    find_library(APPKIT_FRAMEWORK AppKit REQUIRED)
    target_link_libraries(TeakDesk PRIVATE ${APPKIT_FRAMEWORK})
endif()
