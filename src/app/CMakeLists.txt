add_subdirectory(studio)

if(BUILD_EXAMPLE)
    install(DIRECTORY example/config/
        DESTINATION share/gryflux/example
        FILES_MATCHING PATTERN "*.json"
    )
endif()
