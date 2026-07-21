#pragma once

#include "framework/node_base.h"

#include <cstddef>

namespace GryFluxVision
{

class ImageDirectoryInputNode : public GryFlux::NodeBase
{
public:
    explicit ImageDirectoryInputNode(std::size_t outputSlot) : outputSlot_(outputSlot) {}

    void execute(GryFlux::DataPacket &packet, GryFlux::Context &ctx) override;

private:
    std::size_t outputSlot_ = 0;
};

} // namespace GryFluxVision
