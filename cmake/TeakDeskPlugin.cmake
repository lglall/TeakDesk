include_guard(GLOBAL)

function(teakdesk_add_plugin target plugin_id)
    cmake_parse_arguments(ARG "" "" "SOURCES;QML_FILES" ${ARGN})

    set(plugin_target "teakdesk_plugin_${target}")
    qt_add_library(${plugin_target} MODULE ${ARG_SOURCES})

    target_include_directories(${plugin_target} PRIVATE
        "${TEAKDESK_ROOT_DIR}/src"
    )
    target_link_libraries(${plugin_target} PRIVATE Qt6::Core)

    set(output_dir "${TEAKDESK_PLUGIN_OUTPUT_DIR}/${plugin_id}")
    file(MAKE_DIRECTORY "${output_dir}")

    set_target_properties(${plugin_target} PROPERTIES
        AUTOMOC ON
        PREFIX ""
        OUTPUT_NAME "teakdesk_plugin_${plugin_id}"
        LIBRARY_OUTPUT_DIRECTORY "${output_dir}"
        RUNTIME_OUTPUT_DIRECTORY "${output_dir}"
    )
    foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set_target_properties(${plugin_target} PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY_${config} "${output_dir}"
            RUNTIME_OUTPUT_DIRECTORY_${config} "${output_dir}"
        )
    endforeach()

    if(ARG_QML_FILES)
        qt_add_resources(${plugin_target} "teakdesk_plugin_${plugin_id}_qml"
            PREFIX "/teakdesk-plugins/${plugin_id}"
            BASE "${CMAKE_CURRENT_SOURCE_DIR}/qml"
            FILES ${ARG_QML_FILES}
        )
    endif()

    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/plugin.json"
        "${output_dir}/plugin.json"
        COPYONLY
    )
endfunction()
