file(GLOB_RECURSE GRYFLUX_EXAMPLE_NODE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/nodes/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nodes/*/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nodes/*/*/*.cpp"
)

list(FILTER GRYFLUX_EXAMPLE_NODE_SOURCES EXCLUDE REGEX "/nodes/dag_nodes\\.cpp$")

gryflux_add_node_library(gryflux_node_library_example
    SOURCES
        context/register_example_contexts.cpp
        example_pipeline_runtime.cpp
        register_example_nodes.cpp
        slot_pipeline_runtime.cpp
        ${GRYFLUX_EXAMPLE_NODE_SOURCES}
    PUBLIC_INCLUDE_DIRS
        ${CMAKE_CURRENT_SOURCE_DIR}
)

if(OpenCV_FOUND)
    target_sources(gryflux_node_library_example PRIVATE
        image/image_example_nodes.cpp
        image/custom_image_nodes.cpp
    )
    target_link_libraries(gryflux_node_library_example PUBLIC gryflux_node_opencv)
endif()
