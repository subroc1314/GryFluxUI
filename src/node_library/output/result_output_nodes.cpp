#include "output/result_output_nodes.h"

#include "common/vision_packet.h"

#include <stdexcept>

namespace GryFluxVision
{

void DetectionDirectoryOutputNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    (void)visionPacket.GryFlux::SlotPacket::detections(inputSlot_);
}

void SegmentationDirectoryOutputNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    const auto &mask = visionPacket.image(inputSlot_);
    if (mask.empty())
    {
        throw std::runtime_error("分割结果输出节点收到空掩码");
    }
    visionPacket.segmentationMask = mask;
}

void DeepSortVideoOutputNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    const auto &detections = visionPacket.GryFlux::SlotPacket::detections(detectionSlot_);
    const auto &features = visionPacket.tensor(featureSlot_);
    if (detections.size() % 6 != 0)
    {
        throw std::runtime_error("DeepSORT 输出节点收到无效检测数据");
    }
    if (!detections.empty() && features.empty())
    {
        throw std::runtime_error("DeepSORT 输出节点没有收到 ReID 特征");
    }
    visionPacket.trackingDetectionSlot = detectionSlot_;
    visionPacket.trackingFeatureSlot = featureSlot_;
    visionPacket.trackingSlotsReady = true;
}

} // namespace GryFluxVision
