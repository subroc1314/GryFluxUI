include(CMakeParseArguments)

# 声明一个由聚合阶段创建的节点库。第三方依赖在调用方目录内完成探测。
function(gryflux_declare_node_library target)
    cmake_parse_arguments(NODE ""
        "REGISTER_HEADER;REGISTER_FUNCTION"
        "SOURCES;PUBLIC_INCLUDE_DIRS;PRIVATE_INCLUDE_DIRS;PUBLIC_LIBRARIES;PRIVATE_LIBRARIES;REQUIRES_NODE_LIBRARIES;PUBLIC_COMPILE_DEFINITIONS;PRIVATE_COMPILE_DEFINITIONS;PUBLIC_LINK_OPTIONS;PRIVATE_LINK_OPTIONS"
        ${ARGN})
    if(NOT NODE_SOURCES)
        message(FATAL_ERROR "gryflux_declare_node_library(${target}) requires SOURCES")
    endif()
    if(NOT NODE_REGISTER_HEADER OR NOT NODE_REGISTER_FUNCTION)
        message(FATAL_ERROR
            "gryflux_declare_node_library(${target}) requires REGISTER_HEADER and REGISTER_FUNCTION")
    endif()

    get_property(declared GLOBAL PROPERTY GRYFLUX_DECLARED_NODE_LIBRARY_TARGETS)
    if(target IN_LIST declared)
        message(FATAL_ERROR "Node library already declared: ${target}")
    endif()
    set_property(GLOBAL APPEND PROPERTY GRYFLUX_DECLARED_NODE_LIBRARY_TARGETS ${target})
    foreach(field IN ITEMS
            SOURCES PUBLIC_INCLUDE_DIRS PRIVATE_INCLUDE_DIRS PUBLIC_LIBRARIES PRIVATE_LIBRARIES
            REQUIRES_NODE_LIBRARIES PUBLIC_COMPILE_DEFINITIONS PRIVATE_COMPILE_DEFINITIONS
            PUBLIC_LINK_OPTIONS PRIVATE_LINK_OPTIONS REGISTER_HEADER REGISTER_FUNCTION)
        set_property(GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_${field}" "${NODE_${field}}")
    endforeach()
endfunction()

function(gryflux_discover_node_libraries root)
    file(GLOB manifests CONFIGURE_DEPENDS LIST_DIRECTORIES false "${root}/*/CMakeLists.txt")
    list(SORT manifests)
    foreach(manifest IN LISTS manifests)
        include("${manifest}")
    endforeach()
endfunction()

function(gryflux_materialize_node_libraries)
    get_property(declared GLOBAL PROPERTY GRYFLUX_DECLARED_NODE_LIBRARY_TARGETS)
    set(enabled ${declared})

    # 递归剔除缺少节点库依赖的声明，依赖缺失只关闭当前节点库。
    set(changed TRUE)
    while(changed)
        set(changed FALSE)
        set(snapshot ${enabled})
        foreach(target IN LISTS snapshot)
            get_property(required GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_REQUIRES_NODE_LIBRARIES")
            foreach(dependency IN LISTS required)
                if(NOT dependency IN_LIST enabled)
                    list(REMOVE_ITEM enabled ${target})
                    message(STATUS "节点库 ${target} 未启用：缺少节点库依赖 ${dependency}")
                    set(changed TRUE)
                    break()
                endif()
            endforeach()
        endforeach()
    endwhile()

    # 第一阶段创建全部 target，使节点库之间的链接不受发现顺序影响。
    foreach(target IN LISTS enabled)
        get_property(sources GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_SOURCES")
        get_property(public_includes GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_PUBLIC_INCLUDE_DIRS")
        get_property(private_includes GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_PRIVATE_INCLUDE_DIRS")
        get_property(public_definitions GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_PUBLIC_COMPILE_DEFINITIONS")
        get_property(private_definitions GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_PRIVATE_COMPILE_DEFINITIONS")

        add_library(${target} STATIC ${sources})
        target_include_directories(${target} PUBLIC
            ${PROJECT_SOURCE_DIR}/include
            ${public_includes})
        if(private_includes)
            target_include_directories(${target} PRIVATE ${private_includes})
        endif()
        if(public_definitions)
            target_compile_definitions(${target} PUBLIC ${public_definitions})
        endif()
        if(private_definitions)
            target_compile_definitions(${target} PRIVATE ${private_definitions})
        endif()
    endforeach()

    # 第二阶段链接依赖并加入统一注册入口。
    foreach(target IN LISTS enabled)
        get_property(public_libraries GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_PUBLIC_LIBRARIES")
        get_property(private_libraries GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_PRIVATE_LIBRARIES")
        get_property(required GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_REQUIRES_NODE_LIBRARIES")
        get_property(public_link_options GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_PUBLIC_LINK_OPTIONS")
        get_property(private_link_options GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_PRIVATE_LINK_OPTIONS")
        get_property(header GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_REGISTER_HEADER")
        get_property(registrar GLOBAL PROPERTY "GRYFLUX_DECLARED_${target}_REGISTER_FUNCTION")

        target_link_libraries(${target} PUBLIC ${dynamic_libs} ${required} ${public_libraries})
        if(private_libraries)
            target_link_libraries(${target} PRIVATE ${private_libraries})
        endif()
        if(public_link_options)
            target_link_options(${target} PUBLIC ${public_link_options})
        endif()
        if(private_link_options)
            target_link_options(${target} PRIVATE ${private_link_options})
        endif()

        set_property(GLOBAL APPEND PROPERTY GRYFLUX_NODE_LIBRARY_TARGETS ${target})
        set_property(GLOBAL APPEND PROPERTY GRYFLUX_NODE_LIBRARY_HEADERS ${header})
        set_property(GLOBAL APPEND PROPERTY GRYFLUX_NODE_LIBRARY_REGISTRARS ${registrar})
    endforeach()
endfunction()

function(gryflux_finalize_node_libraries target)
    gryflux_materialize_node_libraries()
    get_property(library_targets GLOBAL PROPERTY GRYFLUX_NODE_LIBRARY_TARGETS)
    get_property(library_headers GLOBAL PROPERTY GRYFLUX_NODE_LIBRARY_HEADERS)
    get_property(library_registrars GLOBAL PROPERTY GRYFLUX_NODE_LIBRARY_REGISTRARS)
    if(NOT library_targets)
        message(FATAL_ERROR "No GryFlux node libraries were registered")
    endif()

    set(GRYFLUX_NODE_LIBRARY_INCLUDES "")
    foreach(header IN LISTS library_headers)
        string(APPEND GRYFLUX_NODE_LIBRARY_INCLUDES "#include \"${header}\"\n")
    endforeach()
    set(GRYFLUX_NODE_LIBRARY_CALLS "")
    foreach(registrar IN LISTS library_registrars)
        string(APPEND GRYFLUX_NODE_LIBRARY_CALLS "    ${registrar}(registry);\n")
    endforeach()

    set(generated_source "${CMAKE_CURRENT_BINARY_DIR}/node_library_bundle.cpp")
    set(generated_header "${CMAKE_CURRENT_BINARY_DIR}/node_library_bundle.h")
    configure_file(
        "${PROJECT_SOURCE_DIR}/src/node_library/cmake/node_library_bundle.h.in"
        "${generated_header}"
        @ONLY)
    configure_file(
        "${PROJECT_SOURCE_DIR}/src/node_library/cmake/node_library_bundle.cpp.in"
        "${generated_source}"
        @ONLY)

    add_library(${target} STATIC "${generated_source}" "${generated_header}")
    target_include_directories(${target} PUBLIC
        ${PROJECT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_BINARY_DIR}
        PRIVATE ${PROJECT_SOURCE_DIR}/src/node_library)
    target_link_libraries(${target} PUBLIC ${library_targets} ${dynamic_libs})
endfunction()
