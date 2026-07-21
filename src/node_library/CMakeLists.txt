include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/GryFluxNodeLibrary.cmake)

gryflux_discover_node_libraries("${CMAKE_CURRENT_SOURCE_DIR}/libraries")
gryflux_finalize_node_libraries(gryflux_node_libraries)
