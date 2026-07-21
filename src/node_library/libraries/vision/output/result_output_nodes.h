#pragma once

#include "framework/node_base.h"

#include <cstddef>

namespace GryFluxVision
{

class DetectionDirectoryOutputNode : public GryFlux::NodeBase
{
public:
    explicit DetectionDirectoryOutputNode(std::size_t inputSlot) : inputSlot_(inputSlot) {}
    void execute(GryFlux::DataPacket &packet, GryFlux::Context &ctx) override;

private:
    std::size_t inputSlot_ = 0;
};

class SegmentationDirectoryOutputNode : public GryFlux::NodeBase
{
public:
    explicit SegmentationDirectoryOutputNode(std::size_t inputSlot) : inputSlot_(inputSlot) {}
    void execute(GryFlux::DataPacket &packet, GryFlux::Context &ctx) override;

private:
    std::size_t inputSlot_ = 0;
};

} // namespace GryFluxVision
