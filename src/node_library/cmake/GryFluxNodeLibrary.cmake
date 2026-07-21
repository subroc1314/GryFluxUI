include(CMakeParseArguments)

# 统一节点库的公共头文件、框架链接和可选 OpenCV 依赖。
function(gryflux_add_node_library target)
    cmake_parse_arguments(NODE "OPENCV" "" "SOURCES;PUBLIC_INCLUDE_DIRS;PUBLIC_LIBRARIES" ${ARGN})
    if(NOT NODE_SOURCES)
        message(FATAL_ERROR "gryflux_add_node_library(${target}) requires SOURCES")
    endif()

    add_library(${target} STATIC ${NODE_SOURCES})
    target_include_directories(${target} PUBLIC
        ${PROJECT_SOURCE_DIR}/include
        ${NODE_PUBLIC_INCLUDE_DIRS}
    )
    target_link_libraries(${target} PUBLIC
        ${dynamic_libs}
        ${NODE_PUBLIC_LIBRARIES}
    )

    if(NODE_OPENCV)
        if(NOT TARGET gryflux_node_opencv)
            message(FATAL_ERROR "${target} requires OpenCV, but gryflux_node_opencv is unavailable")
        endif()
        target_link_libraries(${target} PUBLIC gryflux_node_opencv)
    endif()
endfunction()
