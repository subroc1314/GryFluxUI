find_package(OpenCV QUIET COMPONENTS core imgproc)
if(OpenCV_FOUND)
    gryflux_declare_node_library(gryflux_node_library_image_example
        SOURCES
            ${CMAKE_CURRENT_LIST_DIR}/custom_image_nodes.cpp
            ${CMAKE_CURRENT_LIST_DIR}/image_example_nodes.cpp
            ${CMAKE_CURRENT_LIST_DIR}/register_library.cpp
        PUBLIC_INCLUDE_DIRS
            ${CMAKE_CURRENT_LIST_DIR}
            ${OpenCV_INCLUDE_DIRS}
        PUBLIC_LIBRARIES
            ${OpenCV_LIBS}
        PUBLIC_COMPILE_DEFINITIONS
            GRYFLUX_HAS_OPENCV=1
        REGISTER_HEADER "libraries/image_example/register_library.h"
        REGISTER_FUNCTION registerImageExampleNodeLibrary)
    message(STATUS "Image example 节点库已启用: OpenCV ${OpenCV_VERSION}")
else()
    message(STATUS "Image example 节点库未启用：缺少 OpenCV core/imgproc")
endif()
