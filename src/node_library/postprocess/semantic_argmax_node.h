#pragma once

#include "framework/node_base.h"

#include <cstddef>

namespace GryFluxVision
{

class SemanticArgmaxNode : public GryFlux::NodeBase
{
public:
    SemanticArgmaxNode(std::size_t inputSlot, std::size_t outputSlot, int classCount)
        : inputSlot_(inputSlot), outputSlot_(outputSlot), classCount_(classCount) {}

    void execute(GryFlux::DataPacket &packet, GryFlux::Context &ctx) override;

private:
    std::size_t inputSlot_ = 0;
    std::size_t outputSlot_ = 0;
    int classCount_ = 21;
};

} // namespace GryFluxVision
