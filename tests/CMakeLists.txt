function(teakdesk_add_test test_name)
    qt_add_executable(${test_name} ${test_name}.cpp ${ARGN})
    target_include_directories(${test_name} PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/src/app
        ${CMAKE_SOURCE_DIR}/src/core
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
)

teakdesk_add_test(tst_theme
    ${CMAKE_SOURCE_DIR}/src/core/ThemeManager.h
    ${CMAKE_SOURCE_DIR}/src/core/ThemeManager.cpp
    ${CMAKE_SOURCE_DIR}/src/core/AppSettings.h
    ${CMAKE_SOURCE_DIR}/src/core/AppSettings.cpp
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
    ${CMAKE_SOURCE_DIR}/src/core/Logging.h
    ${CMAKE_SOURCE_DIR}/src/core/Logging.cpp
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
