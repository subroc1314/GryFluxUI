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

} // namespace GryFluxVision
