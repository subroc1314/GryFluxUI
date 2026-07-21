#pragma once

#include "framework/node_library.h"
#include "framework/slot_packet.h"

#include <cstddef>

namespace CustomLibrary
{

class ScaleNode : public GryFlux::NodeLibrary::TypedNode<GryFlux::SlotPacket>
{
public:
    ScaleNode(std::size_t inputSlot, std::size_t outputSlot, double factor)
        : inputSlot_(inputSlot), outputSlot_(outputSlot), factor_(factor) {}

protected:
    void process(GryFlux::SlotPacket &packet, GryFlux::None &) override
    {
        packet.scalar(outputSlot_) = packet.scalar(inputSlot_) * factor_;
    }

private:
    std::size_t inputSlot_ = 0;
    std::size_t outputSlot_ = 0;
    double factor_ = 1.0;
};

} // namespace CustomLibrary
