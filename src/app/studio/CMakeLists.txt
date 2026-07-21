add_executable(gryflux_studio
    api_server.cpp
    ${SRC_DIR}
)

target_link_libraries(gryflux_studio
    gryflux_node_libraries
    ${dynamic_libs}
)

target_include_directories(gryflux_studio PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_definitions(gryflux_studio PRIVATE
    GRYFLUX_SOURCE_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/ui"
    GRYFLUX_SOURCE_EXAMPLE_DIR="${PROJECT_SOURCE_DIR}/src/app/example/config"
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
