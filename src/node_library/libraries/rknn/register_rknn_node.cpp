#include "register_rknn_node.h"

#include "rknn_reid_node.h"

#include <memory>

void registerRknnSpecializedNodes(GryFlux::NodeRegistry &registry)
{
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
