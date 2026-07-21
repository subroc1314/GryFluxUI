#pragma once

#include "framework/node_base.h"

#include <cstddef>

namespace GryFluxVision
{

class RknnReidNode : public GryFlux::NodeBase
{
public:
    RknnReidNode(std::size_t inputSlot, std::size_t outputSlot, std::size_t featureDimension)
        : inputSlot_(inputSlot), outputSlot_(outputSlot), featureDimension_(featureDimension) {}

    void execute(GryFlux::DataPacket &packet, GryFlux::Context &ctx) override;

private:
    std::size_t inputSlot_ = 0;
    std::size_t outputSlot_ = 0;
    std::size_t featureDimension_ = 512;
};

} // namespace GryFluxVision
