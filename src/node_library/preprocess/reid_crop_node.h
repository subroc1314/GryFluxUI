#pragma once

#include "framework/node_base.h"

#include <cstddef>

namespace GryFluxVision
{

class ReidCropNode : public GryFlux::NodeBase
{
public:
    ReidCropNode(std::size_t imageSlot,
                 std::size_t detectionSlot,
                 std::size_t outputSlot,
                 int modelWidth,
                 int modelHeight,
                 std::size_t maxCrops)
        : imageSlot_(imageSlot),
          detectionSlot_(detectionSlot),
          outputSlot_(outputSlot),
          modelWidth_(modelWidth),
          modelHeight_(modelHeight),
          maxCrops_(maxCrops) {}

    void execute(GryFlux::DataPacket &packet, GryFlux::Context &ctx) override;

private:
    std::size_t imageSlot_ = 0;
    std::size_t detectionSlot_ = 0;
    std::size_t outputSlot_ = 0;
    int modelWidth_ = 128;
    int modelHeight_ = 256;
    std::size_t maxCrops_ = 100;
};

} // namespace GryFluxVision
