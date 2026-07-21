find_package(OpenCV QUIET COMPONENTS core imgproc imgcodecs videoio)
find_package(Eigen3 QUIET)
find_path(GRYFLUX_TRACKING_EIGEN_INCLUDE_DIR
    NAMES Eigen/Core
    HINTS "${EIGEN3_INCLUDE_DIR}" "${EIGEN3_INCLUDE_DIRS}"
    PATH_SUFFIXES eigen3)

if(OpenCV_FOUND AND GRYFLUX_TRACKING_EIGEN_INCLUDE_DIR)
    set(tracking_libraries ${OpenCV_LIBS})
    if(TARGET Eigen3::Eigen)
        list(APPEND tracking_libraries Eigen3::Eigen)
    endif()

    gryflux_declare_node_library(gryflux_node_library_tracking
        SOURCES
            ${CMAKE_CURRENT_LIST_DIR}/output/deepsort_video_consumer.cpp
            ${CMAKE_CURRENT_LIST_DIR}/preprocess/reid_crop_node.cpp
            ${CMAKE_CURRENT_LIST_DIR}/source/video_file_source.cpp
            ${CMAKE_CURRENT_LIST_DIR}/deepsort/deepsort_tracker.cpp
            ${CMAKE_CURRENT_LIST_DIR}/deepsort/kalman_filter.cpp
            ${CMAKE_CURRENT_LIST_DIR}/deepsort/linear_assignment.cpp
            ${CMAKE_CURRENT_LIST_DIR}/deepsort/nn_matching.cpp
            ${CMAKE_CURRENT_LIST_DIR}/deepsort/track.cpp
            ${CMAKE_CURRENT_LIST_DIR}/deepsort_video_output_node.cpp
            ${CMAKE_CURRENT_LIST_DIR}/register_library.cpp
            ${CMAKE_CURRENT_LIST_DIR}/register_nodes.cpp
            ${CMAKE_CURRENT_LIST_DIR}/tracking_pipeline_runtime.cpp
            ${CMAKE_CURRENT_LIST_DIR}/tracking_preview.cpp
        PUBLIC_INCLUDE_DIRS
            ${CMAKE_CURRENT_LIST_DIR}
            ${OpenCV_INCLUDE_DIRS}
            ${GRYFLUX_TRACKING_EIGEN_INCLUDE_DIR}
        PUBLIC_LIBRARIES
            ${tracking_libraries}
        REQUIRES_NODE_LIBRARIES
            gryflux_node_library_vision
        PUBLIC_COMPILE_DEFINITIONS
            GRYFLUX_HAS_OPENCV=1
            GRYFLUX_HAS_VIDEO_PREVIEW=1
        REGISTER_HEADER "libraries/tracking/register_library.h"
        REGISTER_FUNCTION registerTrackingNodeLibrary)
    message(STATUS "Tracking 节点库已启用")
else()
    message(STATUS "Tracking 节点库未启用：缺少 OpenCV videoio 或 Eigen3")
endif()
