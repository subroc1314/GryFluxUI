find_package(OpenCV QUIET COMPONENTS core imgproc imgcodecs OPTIONAL_COMPONENTS videoio)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/GryFluxNodeLibrary.cmake)
if(OpenCV_FOUND)
    add_library(gryflux_node_opencv INTERFACE)
    target_compile_definitions(gryflux_node_opencv INTERFACE GRYFLUX_HAS_OPENCV=1)
    target_include_directories(gryflux_node_opencv INTERFACE ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(gryflux_node_opencv INTERFACE ${OpenCV_LIBS})
    message(STATUS "OpenCV 节点能力已启用: ${OpenCV_VERSION}")
else()
    message(STATUS "未找到 OpenCV：图像能力节点不会构建")
endif()

add_subdirectory(example)

if(NOT OpenCV_FOUND)
    message(STATUS "视觉能力节点未启用：需要 OpenCV core/imgproc/imgcodecs")
    return()
endif()

file(GLOB_RECURSE GRYFLUX_CAPABILITY_NODE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/common/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/preprocess/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/postprocess/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/output/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/tracking/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/register_capability_nodes.cpp")

find_package(Eigen3 QUIET)
find_path(GRYFLUX_EIGEN_INCLUDE_DIR
    NAMES Eigen/Core
    HINTS "${EIGEN3_INCLUDE_DIR}" "${EIGEN3_INCLUDE_DIRS}"
    PATH_SUFFIXES eigen3)
set(GRYFLUX_TRACKING_AVAILABLE OFF)
if(OpenCV_videoio_FOUND AND GRYFLUX_EIGEN_INCLUDE_DIR)
    set(GRYFLUX_TRACKING_AVAILABLE ON)
else()
    list(FILTER GRYFLUX_CAPABILITY_NODE_SOURCES EXCLUDE REGEX
        "/source/video_file_source\\.cpp$|/output/deepsort_video_consumer\\.cpp$|/tracking/deepsort/.*\\.cpp$")
endif()

add_library(gryflux_node_library_capabilities STATIC ${GRYFLUX_CAPABILITY_NODE_SOURCES})

target_include_directories(gryflux_node_library_capabilities PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(gryflux_node_library_capabilities PUBLIC
    ${dynamic_libs}
    gryflux_node_opencv
)

if(GRYFLUX_TRACKING_AVAILABLE)
    target_compile_definitions(gryflux_node_library_capabilities PUBLIC GRYFLUX_HAS_TRACKING=1)
    target_include_directories(gryflux_node_library_capabilities PUBLIC ${GRYFLUX_EIGEN_INCLUDE_DIR})
    target_link_libraries(gryflux_node_library_capabilities PUBLIC opencv_videoio)
    if(TARGET Eigen3::Eigen)
        target_link_libraries(gryflux_node_library_capabilities PUBLIC Eigen3::Eigen)
    endif()
    message(STATUS "视频跟踪节点能力已启用")
else()
    message(STATUS "视频跟踪节点能力未启用：需要 OpenCV videoio 和 Eigen3")
endif()

set(GRYFLUX_RKNN_ROOT "" CACHE PATH "RKNN SDK 根目录")
if(NOT GRYFLUX_RKNN_ROOT AND DEFINED ENV{RKNN_ROOT})
    set(GRYFLUX_RKNN_ROOT "$ENV{RKNN_ROOT}")
endif()

find_path(GRYFLUX_RKNN_INCLUDE_DIR
    NAMES rknn_api.h
    HINTS "${GRYFLUX_RKNN_ROOT}/include" "${GRYFLUX_RKNN_ROOT}/librknn_api/include")
find_library(GRYFLUX_RKNN_LIBRARY
    NAMES rknnrt
    HINTS "${GRYFLUX_RKNN_ROOT}/lib" "${GRYFLUX_RKNN_ROOT}/aarch64" "${GRYFLUX_RKNN_ROOT}/librknn_api/aarch64")

if(NOT GRYFLUX_RKNN_INCLUDE_DIR OR NOT GRYFLUX_RKNN_LIBRARY)
    message(STATUS "RKNN 推理能力节点未启用：设置 GRYFLUX_RKNN_ROOT 后重新配置")
    return()
endif()

file(GLOB_RECURSE GRYFLUX_RKNN_NODE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/inference/rknn/*.cpp")

add_library(gryflux_node_library_rknn STATIC ${GRYFLUX_RKNN_NODE_SOURCES})
target_include_directories(gryflux_node_library_rknn PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${GRYFLUX_RKNN_INCLUDE_DIR}
)
target_compile_definitions(gryflux_node_library_rknn PUBLIC GRYFLUX_HAS_RKNN=1)
target_link_libraries(gryflux_node_library_rknn PUBLIC
    gryflux_node_library_capabilities
    ${GRYFLUX_RKNN_LIBRARY}
    dl
)
target_link_options(gryflux_node_library_rknn INTERFACE
    "LINKER:--allow-shlib-undefined"
)

# 安装推理运行库，使 install 目录不依赖配置阶段使用的 SDK 路径。
get_filename_component(GRYFLUX_RKNN_LIBRARY_REAL "${GRYFLUX_RKNN_LIBRARY}" REALPATH)
install(FILES "${GRYFLUX_RKNN_LIBRARY_REAL}" DESTINATION lib RENAME librknnrt.so)
