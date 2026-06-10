file(GLOB_RECURSE GRYFLUX_EXAMPLE_NODE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/nodes/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nodes/*/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nodes/*/*/*.cpp"
)

list(FILTER GRYFLUX_EXAMPLE_NODE_SOURCES EXCLUDE REGEX "/nodes/dag_nodes\\.cpp$")

add_library(gryflux_node_library_example STATIC
    example_pipeline_runtime.cpp
    register_example_nodes.cpp
    ${GRYFLUX_EXAMPLE_NODE_SOURCES}
)

target_include_directories(gryflux_node_library_example PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(gryflux_node_library_example PUBLIC
    ${dynamic_libs}
)

if(GRYFLUX_WITH_OPENCV)
    target_sources(gryflux_node_library_example PRIVATE
        image_example_nodes.cpp
        custom_image_nodes.cpp
        image_pipeline_runtime.cpp
    )
endif()
