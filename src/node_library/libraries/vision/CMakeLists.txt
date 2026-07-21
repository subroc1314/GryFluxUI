find_package(OpenCV QUIET COMPONENTS core imgproc imgcodecs)
if(OpenCV_FOUND)
    gryflux_declare_node_library(gryflux_node_library_vision
        SOURCES
            ${CMAKE_CURRENT_LIST_DIR}/inference/model_inference_node.cpp
            ${CMAKE_CURRENT_LIST_DIR}/output/detection_image_consumer.cpp
            ${CMAKE_CURRENT_LIST_DIR}/output/result_output_nodes.cpp
            ${CMAKE_CURRENT_LIST_DIR}/output/segmentation_image_consumer.cpp
            ${CMAKE_CURRENT_LIST_DIR}/postprocess/semantic_argmax_node.cpp
            ${CMAKE_CURRENT_LIST_DIR}/postprocess/yolox_postprocess_node.cpp
            ${CMAKE_CURRENT_LIST_DIR}/preprocess/letterbox_node.cpp
            ${CMAKE_CURRENT_LIST_DIR}/register_library.cpp
            ${CMAKE_CURRENT_LIST_DIR}/register_nodes.cpp
            ${CMAKE_CURRENT_LIST_DIR}/runtime/vision_pipeline_runtime.cpp
            ${CMAKE_CURRENT_LIST_DIR}/runtime/vision_preview.cpp
            ${CMAKE_CURRENT_LIST_DIR}/source/image_directory_input_node.cpp
            ${CMAKE_CURRENT_LIST_DIR}/source/image_directory_source.cpp
        PUBLIC_INCLUDE_DIRS
            ${CMAKE_CURRENT_LIST_DIR}
            ${OpenCV_INCLUDE_DIRS}
        PUBLIC_LIBRARIES
            ${OpenCV_LIBS}
        PUBLIC_COMPILE_DEFINITIONS
            GRYFLUX_HAS_OPENCV=1
        REGISTER_HEADER "libraries/vision/register_library.h"
        REGISTER_FUNCTION registerVisionNodeLibrary)
    message(STATUS "Vision 节点库已启用: OpenCV ${OpenCV_VERSION}")
else()
    message(STATUS "Vision 节点库未启用：缺少 OpenCV core/imgproc/imgcodecs")
endif()
