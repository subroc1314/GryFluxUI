# 复制本目录后修改目标名和源码列表即可。
gryflux_add_node_library(gryflux_node_library_custom
    SOURCES
        register_custom_nodes.cpp
    PUBLIC_INCLUDE_DIRS
        ${CMAKE_CURRENT_SOURCE_DIR}
)
