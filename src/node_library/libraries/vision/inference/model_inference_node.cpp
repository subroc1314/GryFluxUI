#include "inference/model_inference_node.h"

#include "common/vision_packet.h"
#include "inference/inference_context.h"

#include <stdexcept>

namespace GryFluxVision
{

void ModelInferenceNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &context)
{
    auto &vision = static_cast<VisionPacket &>(packet);
    auto *inference = dynamic_cast<InferenceContext *>(&context);
    if (!inference)
    {
        throw std::runtime_error("inference.Model received an incompatible Context implementation");
    }

    const auto &input = vision.tensor(inputSlot_);
    const auto width = inference->modelWidth();
    const auto height = inference->modelHeight();
    if (width <= 0 || height <= 0 ||
        input.size() != static_cast<std::size_t>(width) * height * 3)
    {
        throw std::runtime_error("Inference input tensor size does not match the selected model");
    }

    vision.modelWidth = static_cast<std::size_t>(width);
    vision.modelHeight = static_cast<std::size_t>(height);
    inference->infer(input, vision.inferenceOutputs);
    if (vision.inferenceOutputs.empty())
    {
        throw std::runtime_error("Inference Context returned no output tensors");
    }
    vision.tensor(outputSlot_) = vision.inferenceOutputs.front().data;
}

} // namespace GryFluxVision
