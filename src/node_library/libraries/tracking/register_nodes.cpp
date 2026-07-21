#include "register_nodes.h"

#include "framework/node_library.h"
#include "preprocess/reid_crop_node.h"
#include "source/image_directory_input_node.h"
#include "deepsort_video_output_node.h"

void registerTrackingNodes(GryFlux::NodeRegistry &registry)
{
    using GryFlux::NodeLibrary::Descriptor;
    using GryFlux::NodeLibrary::inputSlot;
    using GryFlux::NodeLibrary::outputSlot;
    using GryFlux::NodeLibrary::param;
    using GryFlux::NodeLibrary::registerNode;
    using GryFlux::PortType;

    registerNode<GryFluxVision::ImageDirectoryInputNode>(
        registry,
        Descriptor("source.VideoFile.Input", "MP4 视频输入", "输入源")
            .output("image", PortType::Image)
            .stringParam("path", "data/deepsort_dataset/crossroad.mp4"),
        outputSlot("image"));

    registerNode<GryFluxVision::ReidCropNode>(
        registry,
        Descriptor("preprocess.ReIDCrop", "ReID 目标裁剪", "预处理")
            .input("image", PortType::Image)
            .input("detections", PortType::Detections)
            .output("crops", PortType::Tensor)
            .intParam("model_width", 128, 16, 2048)
            .intParam("model_height", 256, 16, 2048)
            .intParam("max_crops", 100, 1, 1000),
        inputSlot("image"),
        inputSlot("detections"),
        outputSlot("crops"),
        param<int>("model_width", 128),
        param<int>("model_height", 256),
        param<std::size_t>("max_crops", 100));

    registerNode<GryFluxVision::DeepSortVideoOutputNode>(
        registry,
        Descriptor("output.DeepSORTVideo.Output", "DeepSORT 跟踪视频输出", "输出源")
            .input("detections", PortType::Detections)
            .input("features", PortType::Tensor)
            .stringParam("path", "output/yolox_deepsort.mp4")
            .intParam("feature_dimension", 512, 512, 512)
            .floatParam("max_cosine_distance", 0.4, 0.0, 2.0)
            .intParam("nn_budget", 100, 1, 10000)
            .intParam("max_age", 30, 1, 10000)
            .intParam("n_init", 3, 1, 100),
        inputSlot("detections"),
        inputSlot("features"));
}
