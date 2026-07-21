#pragma once

#include "framework/node_base.h"

#include <cstddef>

namespace GryFluxVision
{

class DeepSortVideoOutputNode : public GryFlux::NodeBase
{
public:
    DeepSortVideoOutputNode(std::size_t detectionSlot, std::size_t featureSlot)
        : detectionSlot_(detectionSlot), featureSlot_(featureSlot) {}

    void execute(GryFlux::DataPacket &packet, GryFlux::Context &ctx) override;

private:
    std::size_t detectionSlot_ = 0;
    std::size_t featureSlot_ = 0;
};

} // namespace GryFluxVision
