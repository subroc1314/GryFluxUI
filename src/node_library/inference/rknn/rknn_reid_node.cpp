#include "inference/rknn/rknn_reid_node.h"

#include "common/vision_packet.h"
#include "inference/rknn/rknn_context.h"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace GryFluxVision
{

void RknnReidNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &context)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    auto &rknn = static_cast<RknnContext &>(context);
    const auto &input = visionPacket.tensor(inputSlot_);
    const std::size_t cropElements =
        static_cast<std::size_t>(rknn.modelWidth()) * rknn.modelHeight() * 3;
    if (cropElements == 0 || input.size() % cropElements != 0)
    {
        throw std::runtime_error("ReID 输入张量大小与模型不匹配");
    }

    const std::size_t cropCount = input.size() / cropElements;
    if (visionPacket.reidCropValidFlags.size() != cropCount)
    {
        throw std::runtime_error("ReID 裁剪有效标记数量不匹配");
    }
    auto &features = visionPacket.tensor(outputSlot_);
    features.assign(cropCount * featureDimension_, 0.0f);
    std::vector<std::uint8_t> inputBuffer(cropElements);

    for (std::size_t crop = 0; crop < cropCount; ++crop)
    {
        if (!visionPacket.reidCropValidFlags[crop])
        {
            continue;
        }
        const auto begin = input.begin() + static_cast<std::ptrdiff_t>(crop * cropElements);
        std::transform(begin, begin + static_cast<std::ptrdiff_t>(cropElements), inputBuffer.begin(),
                       [](float value) {
                           return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 255.0f));
                       });
        rknn.setInput(inputBuffer);
        rknn.runInference();
        const auto [values, count] = rknn.output(0);
        if (count < featureDimension_)
        {
            throw std::runtime_error("ReID 输出特征维度小于节点配置");
        }
        std::copy(values,
                  values + featureDimension_,
                  features.begin() + static_cast<std::ptrdiff_t>(crop * featureDimension_));
    }
}

} // namespace GryFluxVision
