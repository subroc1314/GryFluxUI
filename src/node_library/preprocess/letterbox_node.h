#pragma once

#include "framework/node_base.h"

#include <cstddef>

namespace GryFluxVision
{

class LetterboxNode : public GryFlux::NodeBase
{
public:
    LetterboxNode(std::size_t inputSlot,
                  std::size_t outputSlot,
                  std::size_t modelWidth,
                  std::size_t modelHeight,
                  int paddingValue)
        : inputSlot_(inputSlot), outputSlot_(outputSlot), modelWidth_(modelWidth),
          modelHeight_(modelHeight), paddingValue_(paddingValue) {}

    void execute(GryFlux::DataPacket &packet, GryFlux::Context &ctx) override;

private:
    std::size_t inputSlot_ = 0;
    std::size_t outputSlot_ = 0;
    std::size_t modelWidth_ = 0;
    std::size_t modelHeight_ = 0;
    int paddingValue_ = 114;
};

} // namespace GryFluxVision
