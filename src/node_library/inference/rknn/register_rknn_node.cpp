#include "inference/rknn/register_rknn_node.h"

#include "inference/rknn/rknn_inference_node.h"
#include "inference/rknn/rknn_reid_node.h"

#include <memory>

void registerRknnInferenceNode(GryFlux::NodeRegistry &registry)
{
    GryFlux::NodeDescriptor descriptor;
    descriptor.type = "inference.RKNN";
    descriptor.displayName = "RKNN 模型推理";
    descriptor.category = "推理";
    descriptor.contextContract = "inference.rknn";
    descriptor.inputs = {{"tensor", GryFlux::PortType::Tensor, false}};
    descriptor.outputs = {{"tensor", GryFlux::PortType::Tensor, false}};
    descriptor.params = {
        GryFlux::makeStringParam("model_path", "data/model/yolox.rknn"),
        GryFlux::makeIntParam("npu_instances", 1, 1, 3)};

    registry.registerNode(
        std::move(descriptor),
        [](const GryFlux::NodeBuildContext &context) {
            return std::make_shared<GryFluxVision::RknnInferenceNode>(
                context.input("tensor").index,
                context.output("tensor").index);
        });

    GryFlux::NodeDescriptor reidDescriptor;
    reidDescriptor.type = "inference.RKNNReID";
    reidDescriptor.displayName = "RKNN ReID 特征提取";
    reidDescriptor.category = "推理";
    reidDescriptor.contextContract = "inference.reid";
    reidDescriptor.inputs = {{"crops", GryFlux::PortType::Tensor, false}};
    reidDescriptor.outputs = {{"features", GryFlux::PortType::Tensor, false}};
    reidDescriptor.params = {
        GryFlux::makeStringParam("model_path", "data/model/osnet_x0_25_market1501_i8.rknn"),
        GryFlux::makeIntParam("npu_instances", 1, 1, 3),
        GryFlux::makeIntParam("feature_dimension", 512, 1, 4096)};

    registry.registerNode(
        std::move(reidDescriptor),
        [](const GryFlux::NodeBuildContext &context) {
            return std::make_shared<GryFluxVision::RknnReidNode>(
                context.input("crops").index,
                context.output("features").index,
                static_cast<std::size_t>(
                    context.params().getOr<int64_t>("feature_dimension", 512)));
        });
}
