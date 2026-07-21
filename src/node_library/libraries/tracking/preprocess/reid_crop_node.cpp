#include "preprocess/reid_crop_node.h"

#include "common/vision_packet.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <stdexcept>

namespace GryFluxVision
{

void ReidCropNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    const auto &image = visionPacket.image(imageSlot_);
    const auto &detections = visionPacket.GryFlux::SlotPacket::detections(detectionSlot_);
    if (image.empty())
    {
        throw std::runtime_error("ReID 裁剪节点收到空图像");
    }
    if (detections.size() % 6 != 0)
    {
        throw std::runtime_error("ReID 裁剪节点收到无效检测数据");
    }

    const std::size_t cropCount = std::min(detections.size() / 6, maxCrops_);
    const std::size_t cropElements = static_cast<std::size_t>(modelWidth_) * modelHeight_ * 3;
    auto &output = visionPacket.tensor(outputSlot_);
    output.assign(cropCount * cropElements, 0.0f);
    visionPacket.reidCropValidFlags.assign(cropCount, 0U);

    for (std::size_t index = 0; index < cropCount; ++index)
    {
        const std::size_t offset = index * 6;
        const int left = std::clamp(static_cast<int>(detections[offset]), 0, image.cols);
        const int top = std::clamp(static_cast<int>(detections[offset + 1]), 0, image.rows);
        const int right = std::clamp(static_cast<int>(detections[offset + 2]), 0, image.cols);
        const int bottom = std::clamp(static_cast<int>(detections[offset + 3]), 0, image.rows);
        if (right <= left || bottom <= top)
        {
            continue;
        }

        cv::Mat resized;
        cv::resize(image(cv::Rect(left, top, right - left, bottom - top)),
                   resized,
                   cv::Size(modelWidth_, modelHeight_));
        cv::cvtColor(resized, resized, cv::COLOR_BGR2RGB);
        if (!resized.isContinuous())
        {
            resized = resized.clone();
        }
        const auto *source = resized.ptr<std::uint8_t>();
        auto target = output.begin() + static_cast<std::ptrdiff_t>(index * cropElements);
        std::transform(source, source + cropElements, target, [](std::uint8_t value) {
            return static_cast<float>(value);
        });
        visionPacket.reidCropValidFlags[index] = 1U;
    }
}

} // namespace GryFluxVision
