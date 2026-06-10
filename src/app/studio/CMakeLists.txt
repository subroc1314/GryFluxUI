add_executable(gryflux_studio
    api_server.cpp
    ${SRC_DIR}
)

target_link_libraries(gryflux_studio
    gryflux_node_library_example
    ${dynamic_libs}
)

target_include_directories(gryflux_studio PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

install(TARGETS gryflux_studio DESTINATION bin)
install(FILES ui/index.html DESTINATION share/gryflux/studio/ui)
