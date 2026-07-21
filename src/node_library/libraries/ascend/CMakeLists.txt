option(GRYFLUX_BUILD_ASCEND_NODE_LIBRARY
    "Build the Ascend node library when its SDK is available" ON)
if(GRYFLUX_BUILD_ASCEND_NODE_LIBRARY)
    set(GRYFLUX_ASCEND_ROOT "" CACHE PATH "Ascend Toolkit 或 NNRT 根目录")
    if(NOT GRYFLUX_ASCEND_ROOT AND DEFINED ENV{ASCEND_HOME_PATH})
        set(GRYFLUX_ASCEND_ROOT "$ENV{ASCEND_HOME_PATH}")
    endif()
    find_path(GRYFLUX_ASCEND_INCLUDE_DIR
        NAMES acl/acl.h acl/acl_mdl.h
        HINTS
            "${GRYFLUX_ASCEND_ROOT}"
            /usr/local/Ascend/ascend-toolkit/latest
            /usr/local/Ascend/nnrt/latest
            /usr/local/Ascend/nnae/latest
        PATH_SUFFIXES include x86_64-linux/include aarch64-linux/include)
    find_library(GRYFLUX_ASCEND_LIBRARY
        NAMES ascendcl
        HINTS
            "${GRYFLUX_ASCEND_ROOT}"
            /usr/local/Ascend/ascend-toolkit/latest
            /usr/local/Ascend/nnrt/latest
            /usr/local/Ascend/nnae/latest
        PATH_SUFFIXES lib64 x86_64-linux/lib64 aarch64-linux/lib64)

    if(GRYFLUX_ASCEND_INCLUDE_DIR AND GRYFLUX_ASCEND_LIBRARY)
        get_filename_component(ascend_library_dir "${GRYFLUX_ASCEND_LIBRARY}" DIRECTORY)
        gryflux_declare_node_library(gryflux_node_library_ascend
            SOURCES
                ${CMAKE_CURRENT_LIST_DIR}/ascend_context.cpp
                ${CMAKE_CURRENT_LIST_DIR}/ascend_output_adapter.cpp
                ${CMAKE_CURRENT_LIST_DIR}/register_ascend_context.cpp
                ${CMAKE_CURRENT_LIST_DIR}/register_library.cpp
            PUBLIC_INCLUDE_DIRS
                ${CMAKE_CURRENT_LIST_DIR}
                ${GRYFLUX_ASCEND_INCLUDE_DIR}
            PUBLIC_LIBRARIES
                ${GRYFLUX_ASCEND_LIBRARY}
                dl
            REQUIRES_NODE_LIBRARIES
                gryflux_node_library_vision
            PUBLIC_LINK_OPTIONS
                "-Wl,-rpath,${ascend_library_dir}"
            REGISTER_HEADER "libraries/ascend/register_library.h"
            REGISTER_FUNCTION registerAscendNodeLibrary)
        message(STATUS "Ascend 节点库已声明: ${GRYFLUX_ASCEND_LIBRARY}")
    else()
        message(STATUS "Ascend 节点库未启用：设置 GRYFLUX_ASCEND_ROOT 或 ASCEND_HOME_PATH")
    endif()
else()
    message(STATUS "Ascend 节点库已禁用")
endif()
