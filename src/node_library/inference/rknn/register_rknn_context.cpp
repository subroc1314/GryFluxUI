#include "inference/rknn/register_rknn_context.h"

#include "inference/rknn/rknn_context.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

void registerRknnInferenceContext(GryFlux::ContextRegistry &registry)
{
    const auto factory = [](const std::string &defaultModel) {
        return [defaultModel](const GryFlux::NodeParams &params) {
            const auto modelPath = params.getOr<std::string>("model_path", defaultModel);
            const auto instanceCount = static_cast<std::size_t>(params.getOr<int64_t>("npu_instances", 1));
            std::vector<std::shared_ptr<GryFlux::Context>> contexts;
            contexts.reserve(instanceCount);
            for (std::size_t i = 0; i < instanceCount; ++i)
            {
                contexts.push_back(std::make_shared<GryFluxVision::RknnContext>(static_cast<int>(i), modelPath));
            }
            return contexts;
        };
    };

    registry.registerContext(
        {"inference.rknn", "RKNN 推理", "inference.rknn", true},
        factory("data/model/yolox.rknn"));
    registry.registerContext(
        {"inference.reid.rknn", "RKNN ReID 推理", "inference.reid", true},
        factory("data/model/osnet_x0_25_market1501_i8.rknn"));
}
