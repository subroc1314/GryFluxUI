#include "register_nodes.h"

#include "framework/node_library.h"
#include "inference/model_inference_node.h"
#include "output/result_output_nodes.h"
#include "postprocess/semantic_argmax_node.h"
#include "postprocess/yolox_postprocess_node.h"
#include "preprocess/letterbox_node.h"
#include "source/image_directory_input_node.h"

void registerVisionNodes(GryFlux::NodeRegistry &registry)
{
    using GryFlux::NodeLibrary::Descriptor;
    using GryFlux::NodeLibrary::inputSlot;
    using GryFlux::NodeLibrary::outputSlot;
    using GryFlux::NodeLibrary::param;
    using GryFlux::NodeLibrary::registerNode;
    using GryFlux::PortType;

    registerNode<GryFluxVision::ImageDirectoryInputNode>(
        registry,
        Descriptor("source.ImageDirectory.Input", "图片文件夹输入", "输入源")
            .output("image", PortType::Image)
            .stringParam("directory", "data/dataset"),
        outputSlot("image"));

    registerNode<GryFluxVision::LetterboxNode>(
        registry,
        Descriptor("preprocess.Letterbox", "Letterbox 图像预处理", "预处理")
            .input("image", PortType::Image)
            .output("tensor", PortType::Tensor)
            .intParam("model_width", 640, 32, 4096)
            .intParam("model_height", 640, 32, 4096)
            .intParam("padding_value", 114, 0, 255),
        inputSlot("image"),
        outputSlot("tensor"),
        param<std::size_t>("model_width", 640),
        param<std::size_t>("model_height", 640),
        param<int>("padding_value", 114));

    registerNode<GryFluxVision::ModelInferenceNode>(
        registry,
        Descriptor("inference.Model", "模型推理", "推理")
            .input("tensor", PortType::Tensor)
            .output("tensor", PortType::Tensor)
            .stringParam("model_path", "data/model/yolox_s.om")
            .intParam("device_id", 0, 0, 31)
            .intParam("npu_instances", 1, 1, 8)
            .context("inference.model"),
        inputSlot("tensor"),
        outputSlot("tensor"));

    registerNode<GryFluxVision::YoloXPostprocessNode>(
        registry,
        Descriptor("postprocess.YoloX", "YOLOX 解码与 NMS", "后处理")
            .input("tensor", PortType::Tensor)
            .output("detections", PortType::Detections)
            .intParam("class_count", 80, 1, 1000)
            .floatParam("confidence_threshold", 0.25, 0.0, 1.0)
            .floatParam("nms_threshold", 0.45, 0.0, 1.0)
            .intParam("max_detections", 128, 1, 1000),
        inputSlot("tensor"),
        outputSlot("detections"),
        param<int>("class_count", 80),
        param<float>("confidence_threshold", 0.25f),
        param<float>("nms_threshold", 0.45f),
        param<std::size_t>("max_detections", 128));

    registerNode<GryFluxVision::SemanticArgmaxNode>(
        registry,
        Descriptor("postprocess.SemanticArgmax", "语义分割 Argmax", "后处理")
            .input("tensor", PortType::Tensor)
            .output("mask", PortType::Image)
            .intParam("class_count", 21, 2, 256),
        inputSlot("tensor"),
        outputSlot("mask"),
        param<int>("class_count", 21));

    registerNode<GryFluxVision::DetectionDirectoryOutputNode>(
        registry,
        Descriptor("output.DetectionDirectory.Output", "检测图片文件夹输出", "输出源")
            .input("detections", PortType::Detections)
            .stringParam("directory", "output"),
        inputSlot("detections"));

    registerNode<GryFluxVision::SegmentationDirectoryOutputNode>(
        registry,
        Descriptor("output.SegmentationDirectory.Output", "分割图片文件夹输出", "输出源")
            .input("mask", PortType::Image)
            .stringParam("directory", "output")
            .floatParam("overlay_alpha", 0.4, 0.0, 1.0),
        inputSlot("mask"));

}
