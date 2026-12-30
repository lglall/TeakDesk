cmake_minimum_required(VERSION 3.24)

project(TeakDesk VERSION 0.1.0 LANGUAGES CXX)

if(APPLE)
    enable_language(OBJCXX)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 12.0 CACHE STRING "Minimum macOS version" FORCE)
elseif(WIN32)
    enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    Widgets
    Network
    Sql
    LinguistTools
    Test
)

qt_standard_project_setup(REQUIRES 6.12)

set_source_files_properties(src/ui/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

if(WIN32)
    set(TEAKDESK_PLATFORM_SOURCES
        src/platform/win/WinMaterialBackend.h
        src/platform/win/WinMaterialBackend.cpp
        src/platform/win/WinAutoStart.cpp
        src/platform/win/WinShellContextMenu.cpp
        src/platform/win/WinSystemNewTypes.cpp
        src/platform/win/WinTaskbar.cpp
        src/platform/win/WinDesktopLayer.cpp
        src/platform/win/WinDesktopWindow.h
        src/platform/win/WinDesktopWindow.cpp
        src/platform/win/WinDesktopWatcher.cpp
    )
elseif(APPLE)
    set(TEAKDESK_PLATFORM_SOURCES
        src/platform/mac/MacMaterialBackend.h
        src/platform/mac/MacMaterialBackend.mm
        src/platform/mac/MacAutoStart.mm
        src/platform/mac/MacShellContextMenu.mm
        src/platform/mac/MacSystemNewTypes.cpp
        src/platform/mac/MacTaskbar.mm
        src/platform/mac/MacDesktopLayer.mm
        src/platform/mac/MacDesktopWatcher.mm
    )
else()
    # Linux 桌面窗口层（_NET_WM_WINDOW_TYPE_DESKTOP）经 xcb 直接写入 X 属性
    find_package(XCB REQUIRED)
    set(TEAKDESK_PLATFORM_SOURCES
        src/platform/linux/LinuxMaterialBackend.h
        src/platform/linux/LinuxMaterialBackend.cpp
        src/platform/linux/LinuxAutoStart.cpp
        src/platform/linux/LinuxShellContextMenu.cpp
        src/platform/linux/LinuxSystemNewTypes.cpp
        src/platform/linux/LinuxTaskbar.cpp
        src/platform/linux/LinuxDesktopLayer.cpp
        src/platform/linux/LinuxDesktopWatcher.cpp
    )
endif()

qt_add_executable(TeakDesk
    src/main.cpp
    src/app/AppController.h
    src/app/AppController.cpp
    src/app/SingleInstanceGuard.h
    src/app/SingleInstanceGuard.cpp
    src/app/TrayController.h
    src/app/TrayController.cpp
    src/core/Logging.h
    src/core/Logging.cpp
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
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/TeakDesk_qml_module
    SOURCES
        src/app/WindowManager.h
        src/app/WindowManager.cpp
        src/core/AppSettings.h
        src/core/AppSettings.cpp
        src/core/AutoStart.h
        src/core/TimeZoneCatalog.h
        src/core/TimeZoneCatalog.cpp
        src/core/AutoStartManager.h
        src/core/AutoStartManager.cpp
        src/core/DesktopContextMenu.h
        src/core/DesktopContextMenu.cpp
        src/core/DesktopLayout.h
        src/core/DesktopLayout.cpp
        src/core/DesktopPlacement.h
        src/core/DesktopPlacement.cpp
        src/core/DesktopResize.h
        src/core/DesktopResize.cpp
        src/core/DesktopSnap.h
        src/core/DesktopSnap.cpp
        src/core/FileIconProvider.h
        src/core/FileIconProvider.cpp
        src/core/PluginRegistry.h
        src/core/PluginRegistry.cpp
        src/core/ShellContextMenu.h
        src/core/ShellContextMenu.cpp
        src/core/SystemNewTypes.h
        src/core/Taskbar.h
        src/core/DesktopLayer.h
        src/core/DesktopWatcher.h
        src/core/ThemeManager.h
        src/core/ThemeManager.cpp
        src/core/MaterialBackend.h
        src/core/MaterialBackend.cpp
        src/core/LanguageManager.h
        src/core/LanguageManager.cpp
        src/sdk/DeskSDK.h
        src/sdk/DeskSDK.cpp
        src/sdk/DeskSdkSys.h
        src/sdk/DeskSdkSys.cpp
        src/sdk/DeskSdkFile.h
        src/sdk/DeskSdkFile.cpp
        src/sdk/DeskSdkNet.h
        src/sdk/DeskSdkNet.cpp
        src/sdk/DeskSdkDb.h
        src/sdk/DeskSdkDb.cpp
        src/sdk/DeskSdkUtils.h
        ${TEAKDESK_PLATFORM_SOURCES}
    QML_FILES
        src/ui/MainWindow.qml
        src/ui/ClockSettingsWindow.qml
        src/ui/FolderSettingsWindow.qml
        src/ui/PluginMarketWindow.qml
        src/ui/SettingsWindow.qml
        src/ui/Theme.qml
        src/ui/components/AppTitleBar.qml
        src/ui/components/AppearanceSettingsPage.qml
        src/ui/components/BaseWindow.qml
        src/ui/components/Checkbox.qml
        src/ui/components/DesktopContainer.qml
        src/ui/components/DesktopItem.qml
        src/ui/components/DesktopResizeHandle.qml
        src/ui/components/DesktopSurface.qml
        src/ui/components/DialogActionBar.qml
        src/ui/components/DialogCard.qml
        src/ui/components/DialogListBox.qml
        src/ui/components/DialogWindow.qml
        src/ui/components/Dropdown.qml
        src/ui/components/EffectLayer.qml
        src/ui/components/FileWidget.qml
        src/ui/components/FolderWidget.qml
        src/ui/components/GeneralSettingsPage.qml
        src/ui/components/GlassSurface.qml
        src/ui/components/IconButton.qml
        src/ui/components/PluginPlaceholder.qml
        src/ui/components/PluginTitleBar.qml
        src/ui/components/ScrollBar.qml
        src/ui/components/SegmentedControl.qml
        src/ui/components/SettingRow.qml
        src/ui/components/SidebarItem.qml
        src/ui/components/TextButton.qml
        src/ui/components/TextInputField.qml
        src/ui/components/ToggleSwitch.qml
)

qt_add_translations(TeakDesk
    TS_FILES
        i18n/teakdesk_zh_CN.ts
    RESOURCE_PREFIX "/i18n"
)

qt_add_resources(TeakDesk "teakdesk_assets"
    PREFIX "/assets"
    BASE "assets"
    FILES
        assets/icons/app_16.png
        assets/icons/app_32.png
        assets/icons/app_64.png
        assets/tray/tray_16.png
        assets/tray/tray_32.png
        assets/tray/tray_48.png
        assets/tray/trayTemplate.png
        assets/tray/trayTemplate@2x.png
)

target_include_directories(TeakDesk PRIVATE
    src
    src/app
    src/core
    src/sdk
)

target_link_libraries(TeakDesk PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql
)

if(WIN32)
    target_sources(TeakDesk PRIVATE assets/teakdesk.rc)
    target_link_libraries(TeakDesk PRIVATE user32 dwmapi shell32 shlwapi ole32 oleacc uuid)
elseif(APPLE)
    find_library(APPKIT_FRAMEWORK AppKit REQUIRED)
    find_library(APPLICATION_SERVICES_FRAMEWORK ApplicationServices REQUIRED)
    target_link_libraries(TeakDesk PRIVATE ${APPKIT_FRAMEWORK} ${APPLICATION_SERVICES_FRAMEWORK})
else()
    target_link_libraries(TeakDesk PRIVATE XCB::XCB)
endif()

# 内置 QML 脚本插件模板：只读复制到构建产物 plugin-templates/，供运行时与测试读取
add_custom_target(teakdesk_plugin_templates ALL
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${CMAKE_BINARY_DIR}/plugin-templates"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/plugin-templates"
            "${CMAKE_BINARY_DIR}/plugin-templates"
    COMMENT "Copying plugin templates"
)
add_dependencies(TeakDesk teakdesk_plugin_templates)

enable_testing()
add_subdirectory(tests)
