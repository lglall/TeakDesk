function(teakdesk_add_test test_name)
    qt_add_executable(${test_name} ${test_name}.cpp ${ARGN})
    target_include_directories(${test_name} PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/src/app
        ${CMAKE_SOURCE_DIR}/src/core
        ${CMAKE_SOURCE_DIR}/src/sdk
    )
    target_link_libraries(${test_name} PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Test
    )
    add_test(NAME ${test_name} COMMAND ${test_name})
endfunction()

teakdesk_add_test(tst_appsettings
    ${CMAKE_SOURCE_DIR}/src/core/AppSettings.h
    ${CMAKE_SOURCE_DIR}/src/core/AppSettings.cpp
    ${CMAKE_SOURCE_DIR}/src/core/TimeZoneCatalog.h
    ${CMAKE_SOURCE_DIR}/src/core/TimeZoneCatalog.cpp
)

teakdesk_add_test(tst_theme
    ${CMAKE_SOURCE_DIR}/src/core/ThemeManager.h
    ${CMAKE_SOURCE_DIR}/src/core/ThemeManager.cpp
    ${CMAKE_SOURCE_DIR}/src/core/AppSettings.h
    ${CMAKE_SOURCE_DIR}/src/core/AppSettings.cpp
    ${CMAKE_SOURCE_DIR}/src/core/TimeZoneCatalog.h
    ${CMAKE_SOURCE_DIR}/src/core/TimeZoneCatalog.cpp
)

teakdesk_add_test(tst_material
    ${CMAKE_SOURCE_DIR}/src/core/MaterialBackend.h
    ${CMAKE_SOURCE_DIR}/src/core/MaterialBackend.cpp
)

teakdesk_add_test(tst_language
    ${CMAKE_SOURCE_DIR}/src/core/LanguageManager.h
    ${CMAKE_SOURCE_DIR}/src/core/LanguageManager.cpp
    ${CMAKE_SOURCE_DIR}/src/core/AppSettings.h
    ${CMAKE_SOURCE_DIR}/src/core/AppSettings.cpp
    ${CMAKE_SOURCE_DIR}/src/core/TimeZoneCatalog.h
    ${CMAKE_SOURCE_DIR}/src/core/TimeZoneCatalog.cpp
    ${CMAKE_SOURCE_DIR}/src/core/Logging.h
    ${CMAKE_SOURCE_DIR}/src/core/Logging.cpp
)

teakdesk_add_test(tst_desktoplayout
    ${CMAKE_SOURCE_DIR}/src/core/DesktopLayout.h
    ${CMAKE_SOURCE_DIR}/src/core/DesktopLayout.cpp
    ${CMAKE_SOURCE_DIR}/src/core/DesktopPlacement.h
    ${CMAKE_SOURCE_DIR}/src/core/DesktopPlacement.cpp
    ${CMAKE_SOURCE_DIR}/src/core/DesktopResize.h
    ${CMAKE_SOURCE_DIR}/src/core/DesktopResize.cpp
    ${CMAKE_SOURCE_DIR}/src/core/DesktopSnap.h
    ${CMAKE_SOURCE_DIR}/src/core/DesktopSnap.cpp
    ${CMAKE_SOURCE_DIR}/src/core/PluginRegistry.h
    ${CMAKE_SOURCE_DIR}/src/core/PluginRegistry.cpp
    ${CMAKE_SOURCE_DIR}/src/core/Logging.h
    ${CMAKE_SOURCE_DIR}/src/core/Logging.cpp
)
target_compile_definitions(tst_desktoplayout PRIVATE
    TEAKDESK_TEST_TEMPLATE_DIR="${CMAKE_BINARY_DIR}/plugin-templates"
)
add_dependencies(tst_desktoplayout teakdesk_plugin_templates)
# 名称换行高度计算依赖 QFont/QTextLayout（需 QGuiApplication），无人值守环境统一走 offscreen 平台
if(WIN32)
    # Windows offscreen 平台不会自动加载系统字体，需显式指定字体目录，否则换行测量失真
    set_tests_properties(tst_desktoplayout PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_FONTDIR=C:/Windows/Fonts"
    )
else()
    set_tests_properties(tst_desktoplayout PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

teakdesk_add_test(tst_plugins
    ${CMAKE_SOURCE_DIR}/src/core/PluginRegistry.h
    ${CMAKE_SOURCE_DIR}/src/core/PluginRegistry.cpp
    ${CMAKE_SOURCE_DIR}/src/core/Logging.h
    ${CMAKE_SOURCE_DIR}/src/core/Logging.cpp
)
target_compile_definitions(tst_plugins PRIVATE
    TEAKDESK_TEST_TEMPLATE_DIR="${CMAKE_BINARY_DIR}/plugin-templates"
)
add_dependencies(tst_plugins teakdesk_plugin_templates)

teakdesk_add_test(tst_sdk
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSDK.h
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSDK.cpp
    ${CMAKE_SOURCE_DIR}/src/core/AppSettings.h
    ${CMAKE_SOURCE_DIR}/src/core/AppSettings.cpp
    ${CMAKE_SOURCE_DIR}/src/core/TimeZoneCatalog.h
    ${CMAKE_SOURCE_DIR}/src/core/TimeZoneCatalog.cpp
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSdkSys.h
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSdkSys.cpp
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSdkFile.h
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSdkFile.cpp
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSdkNet.h
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSdkNet.cpp
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSdkDb.h
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSdkDb.cpp
    ${CMAKE_SOURCE_DIR}/src/sdk/DeskSdkUtils.h
)
target_link_libraries(tst_sdk PRIVATE
    Qt6::Network
    Qt6::Sql
)

if(WIN32)
    target_sources(tst_material PRIVATE
        ${CMAKE_SOURCE_DIR}/src/platform/win/WinMaterialBackend.h
        ${CMAKE_SOURCE_DIR}/src/platform/win/WinMaterialBackend.cpp
    )
    target_link_libraries(tst_material PRIVATE dwmapi)
elseif(APPLE)
    target_sources(tst_material PRIVATE
        ${CMAKE_SOURCE_DIR}/src/platform/mac/MacMaterialBackend.h
        ${CMAKE_SOURCE_DIR}/src/platform/mac/MacMaterialBackend.mm
    )
    target_link_libraries(tst_material PRIVATE ${APPKIT_FRAMEWORK})
else()
    target_sources(tst_material PRIVATE
        ${CMAKE_SOURCE_DIR}/src/platform/linux/LinuxMaterialBackend.h
        ${CMAKE_SOURCE_DIR}/src/platform/linux/LinuxMaterialBackend.cpp
    )
endif()
