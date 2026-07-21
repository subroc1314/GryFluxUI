#include "inference/rknn/rknn_inference_node.h"

#include "common/vision_packet.h"
#include "inference/rknn/rknn_context.h"

#include <algorithm>
#include <stdexcept>

namespace GryFluxVision
{

void RknnInferenceNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &context)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    auto &rknn = static_cast<RknnContext &>(context);
    const auto &tensor = visionPacket.tensor(inputSlot_);
    const std::size_t expected = static_cast<std::size_t>(rknn.modelWidth()) * rknn.modelHeight() * 3;
    if (tensor.size() != expected)
    {
        throw std::runtime_error("RKNN 输入槽位大小与模型不匹配");
    }

    if (visionPacket.inputData.size() != expected)
    {
        visionPacket.inputData.resize(expected);
        std::transform(tensor.begin(), tensor.end(), visionPacket.inputData.begin(), [](float value) {
            return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 255.0f));
        });
    }
    visionPacket.modelWidth = static_cast<std::size_t>(rknn.modelWidth());
    visionPacket.modelHeight = static_cast<std::size_t>(rknn.modelHeight());
    rknn.setInput(visionPacket.inputData);
    rknn.runInference();

    visionPacket.inferenceOutputs.resize(rknn.outputCount());
    for (std::size_t i = 0; i < rknn.outputCount(); ++i)
    {
        const auto [values, elementCount] = rknn.output(i);
        const auto &attr = rknn.outputAttr(i);
        auto &output = visionPacket.inferenceOutputs[i];
        output.data.assign(values, values + elementCount);
        output.dims.assign(attr.dims, attr.dims + attr.n_dims);
        if (attr.n_dims >= 4 && attr.fmt == RKNN_TENSOR_NCHW)
        {
            output.layout = TensorLayout::NCHW;
            output.channels = attr.dims[1];
            output.height = attr.dims[2];
            output.width = attr.dims[3];
        }
        else if (attr.n_dims >= 4 && attr.fmt == RKNN_TENSOR_NHWC)
        {
            output.layout = TensorLayout::NHWC;
            output.height = attr.dims[1];
            output.width = attr.dims[2];
            output.channels = attr.dims[3];
        }
        else
        {
            output.layout = TensorLayout::Unknown;
            output.channels = output.height = output.width = 0;
        }
    }

    auto &outputSlot = visionPacket.tensor(outputSlot_);
    outputSlot = visionPacket.inferenceOutputs.empty()
                     ? std::vector<float>{}
                     : visionPacket.inferenceOutputs.front().data;
}

} // namespace GryFluxVision
