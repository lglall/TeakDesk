if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.24)
    project(teakdesk_plugin_container LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
    qt_standard_project_setup(REQUIRES 6.12)
    get_filename_component(TEAKDESK_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    if(NOT DEFINED TEAKDESK_PLUGIN_OUTPUT_DIR)
        set(TEAKDESK_PLUGIN_OUTPUT_DIR "${CMAKE_BINARY_DIR}/plugins")
    endif()
    list(APPEND CMAKE_MODULE_PATH "${TEAKDESK_ROOT_DIR}/cmake")
    include(TeakDeskPlugin)
endif()

teakdesk_add_plugin(container container
    SOURCES
        "${TEAKDESK_ROOT_DIR}/src/plugin/TeakDeskPlugin.h"
        ContainerPlugin.h
        ContainerPlugin.cpp
    QML_FILES
        qml/ContainerWidget.qml
)
