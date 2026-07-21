add_executable(gryflux_studio
    api_server.cpp
    ${SRC_DIR}
)

target_link_libraries(gryflux_studio
    gryflux_node_library_example
    ${dynamic_libs}
)

if(TARGET gryflux_node_library_capabilities)
    target_link_libraries(gryflux_studio gryflux_node_library_capabilities)
endif()

if(TARGET gryflux_node_library_rknn)
    target_link_libraries(gryflux_studio gryflux_node_library_rknn)
    target_compile_definitions(gryflux_studio PRIVATE GRYFLUX_HAS_RKNN=1)
else()
    target_compile_definitions(gryflux_studio PRIVATE GRYFLUX_HAS_RKNN=0)
endif()

target_include_directories(gryflux_studio PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(BUILD_STUDIO)
    target_compile_definitions(gryflux_studio PRIVATE GRYFLUX_ENABLE_UI=1)
    message(STATUS "GryFlux HTTP/UI mode enabled")
else()
    target_compile_definitions(gryflux_studio PRIVATE GRYFLUX_ENABLE_UI=0)
    message(STATUS "GryFlux headless-only executable enabled")
endif()

install(TARGETS gryflux_studio DESTINATION bin)
if(BUILD_STUDIO)
    install(FILES ui/index.html ui/profiler.html DESTINATION share/gryflux/studio/ui)
endif()
