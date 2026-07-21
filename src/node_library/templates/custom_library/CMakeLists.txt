# 将本目录复制到 libraries/<name>/ 后修改 target 和源码列表。
set(node_root "${PROJECT_SOURCE_DIR}/src/node_library")
file(RELATIVE_PATH custom_library_dir "${node_root}" "${CMAKE_CURRENT_LIST_DIR}")

gryflux_declare_node_library(gryflux_node_library_custom
    SOURCES
        ${CMAKE_CURRENT_LIST_DIR}/register_library.cpp
        ${CMAKE_CURRENT_LIST_DIR}/register_nodes.cpp
    PUBLIC_INCLUDE_DIRS
        ${CMAKE_CURRENT_LIST_DIR}
    REGISTER_HEADER "${custom_library_dir}/register_library.h"
    REGISTER_FUNCTION registerCustomNodeLibrary)
