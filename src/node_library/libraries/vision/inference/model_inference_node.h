#pragma once

#include "framework/node_base.h"

#include <cstddef>

namespace GryFluxVision
{

class ModelInferenceNode : public GryFlux::NodeBase
{
public:
    ModelInferenceNode(std::size_t inputSlot, std::size_t outputSlot)
        : inputSlot_(inputSlot), outputSlot_(outputSlot) {}

    void execute(GryFlux::DataPacket &packet, GryFlux::Context &context) override;

private:
    std::size_t inputSlot_ = 0;
    std::size_t outputSlot_ = 0;
};

} // namespace GryFluxVision
