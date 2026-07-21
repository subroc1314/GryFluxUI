file(GLOB_RECURSE example_node_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/nodes/*.cpp")

gryflux_declare_node_library(gryflux_node_library_example
    SOURCES
        ${CMAKE_CURRENT_LIST_DIR}/context/register_example_contexts.cpp
        ${CMAKE_CURRENT_LIST_DIR}/example_pipeline_runtime.cpp
        ${CMAKE_CURRENT_LIST_DIR}/register_library.cpp
        ${CMAKE_CURRENT_LIST_DIR}/register_nodes.cpp
        ${CMAKE_CURRENT_LIST_DIR}/slot_pipeline_runtime.cpp
        ${example_node_sources}
    PUBLIC_INCLUDE_DIRS
        ${CMAKE_CURRENT_LIST_DIR}
    REGISTER_HEADER "libraries/example/register_library.h"
    REGISTER_FUNCTION registerExampleNodeLibrary)
