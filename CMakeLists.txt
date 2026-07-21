cmake_minimum_required(VERSION 3.16.0)
project(GryFlux VERSION 1.0.0 LANGUAGES CXX C)

# 语言标准
set(CXX_STD "17" CACHE STRING "C++ standard")
set(CMAKE_CXX_STANDARD ${CXX_STD})
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 构建输出
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib")

# 构建选项
option(BUILD_EXAMPLE "Install example graph JSON files" ON)
option(BUILD_STUDIO "Enable the HTTP/UI mode in the GryFlux executable" ON)
option(BUILD_TEST "Build tests" OFF)
option(GRYFLUX_ENABLE_PROFILING "Compile graph profiling support" ON)

# 默认安装到源码目录，显式传入前缀时保持调用方设置。
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${PROJECT_SOURCE_DIR}/install" CACHE PATH "Install path" FORCE)
endif()

# 构建产物使用相对路径，安装产物只查找自身 lib 目录。
set(CMAKE_BUILD_RPATH_USE_ORIGIN TRUE)
set(CMAKE_INSTALL_RPATH "$ORIGIN/../lib")

# 所有目标共享的框架头文件和编译配置。
add_library(project_includes INTERFACE)
target_include_directories(project_includes INTERFACE
    ${PROJECT_SOURCE_DIR}/include
)
target_compile_options(project_includes INTERFACE
    -Wall
    -Wno-class-memaccess
    -Wno-deprecated-declarations
    -Wno-sign-compare
)
if(GRYFLUX_ENABLE_PROFILING)
    target_compile_definitions(project_includes INTERFACE GRYFLUX_BUILD_PROFILING=1)
    message(STATUS "Graph profiling support compiled in (runtime default: disabled)")
else()
    target_compile_definitions(project_includes INTERFACE GRYFLUX_BUILD_PROFILING=0)
    message(STATUS "Graph profiling support compiled out")
endif()

# 保留旧节点库使用的公共链接集合，具体能力依赖由各节点库追加。
set(dynamic_libs pthread project_includes)

# GCC 9 之前的 filesystem 需要单独链接。
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
    list(APPEND dynamic_libs stdc++fs)
    message(STATUS "Adding stdc++fs library for GCC ${CMAKE_CXX_COMPILER_VERSION}")
endif()

# 框架核心源码仍由最终应用统一编译。
aux_source_directory(${PROJECT_SOURCE_DIR}/src/common SRC_DIR)
aux_source_directory(${PROJECT_SOURCE_DIR}/src/framework SRC_DIR)
aux_source_directory(${PROJECT_SOURCE_DIR}/src/utils SRC_DIR)

add_subdirectory(src/node_library)
add_subdirectory(src/app)

if(BUILD_TEST)
    add_subdirectory(src/tests)
endif()

message(STATUS "Build configuration complete")
