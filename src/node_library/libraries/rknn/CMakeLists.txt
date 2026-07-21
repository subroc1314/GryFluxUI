option(GRYFLUX_BUILD_RKNN_NODE_LIBRARY
    "Build the RKNN node library when its SDK is available" ON)
if(GRYFLUX_BUILD_RKNN_NODE_LIBRARY)
    set(GRYFLUX_RKNN_ROOT "" CACHE PATH "RKNN SDK 根目录")
    if(NOT GRYFLUX_RKNN_ROOT AND DEFINED ENV{RKNN_ROOT})
        set(GRYFLUX_RKNN_ROOT "$ENV{RKNN_ROOT}")
    endif()
    if(NOT GRYFLUX_RKNN_ROOT)
        set(GRYFLUX_RKNN_ROOT "/usr")
    endif()
    find_path(GRYFLUX_RKNN_INCLUDE_DIR
        NAMES rknn_api.h
        HINTS
            "${GRYFLUX_RKNN_ROOT}/include"
            "${GRYFLUX_RKNN_ROOT}/librknn_api/include")
    find_library(GRYFLUX_RKNN_LIBRARY
        NAMES rknnrt
        HINTS
            "${GRYFLUX_RKNN_ROOT}/lib"
            "${GRYFLUX_RKNN_ROOT}/aarch64"
            "${GRYFLUX_RKNN_ROOT}/librknn_api/aarch64")

    if(GRYFLUX_RKNN_INCLUDE_DIR AND GRYFLUX_RKNN_LIBRARY)
        gryflux_declare_node_library(gryflux_node_library_rknn
            SOURCES
                ${CMAKE_CURRENT_LIST_DIR}/register_rknn_context.cpp
                ${CMAKE_CURRENT_LIST_DIR}/register_library.cpp
                ${CMAKE_CURRENT_LIST_DIR}/register_rknn_node.cpp
                ${CMAKE_CURRENT_LIST_DIR}/rknn_context.cpp
                ${CMAKE_CURRENT_LIST_DIR}/rknn_reid_node.cpp
            PUBLIC_INCLUDE_DIRS
                ${CMAKE_CURRENT_LIST_DIR}
                ${GRYFLUX_RKNN_INCLUDE_DIR}
            PUBLIC_LIBRARIES
                ${GRYFLUX_RKNN_LIBRARY}
                dl
            REQUIRES_NODE_LIBRARIES
                gryflux_node_library_vision
            PUBLIC_LINK_OPTIONS
                "LINKER:--allow-shlib-undefined"
            REGISTER_HEADER "libraries/rknn/register_library.h"
            REGISTER_FUNCTION registerRknnNodeLibrary)

        get_filename_component(rknn_library_real "${GRYFLUX_RKNN_LIBRARY}" REALPATH)
        install(FILES "${rknn_library_real}" DESTINATION lib RENAME librknnrt.so)
        message(STATUS "RKNN 节点库已声明: ${GRYFLUX_RKNN_LIBRARY}")
    else()
        message(STATUS "RKNN 节点库未启用：设置 GRYFLUX_RKNN_ROOT")
    endif()
else()
    message(STATUS "RKNN 节点库已禁用")
endif()
