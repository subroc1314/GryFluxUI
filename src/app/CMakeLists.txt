if(BUILD_STUDIO)
    add_subdirectory(studio)
endif()

if(BUILD_EXAMPLE)
    install(DIRECTORY example/config/
        DESTINATION share/gryflux/example
        FILES_MATCHING PATTERN "*.json"
    )
endif()
