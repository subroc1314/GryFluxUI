#include "deepsort_video_output_node.h"

#include "common/vision_packet.h"

#include <stdexcept>

namespace GryFluxVision
{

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
