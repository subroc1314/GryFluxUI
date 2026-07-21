#pragma once

#include "framework/node_base.h"

#include <cstddef>
#include <vector>

namespace GryFluxVision
{

class YoloXPostprocessNode : public GryFlux::NodeBase
{
public:
    YoloXPostprocessNode(std::size_t inputSlot,
                         std::size_t outputSlot,
                         int classCount,
                         float confidenceThreshold,
                         float nmsThreshold,
                         std::size_t maxDetections)
        : inputSlot_(inputSlot), outputSlot_(outputSlot), classCount_(classCount),
          confidenceThreshold_(confidenceThreshold), nmsThreshold_(nmsThreshold),
          maxDetections_(maxDetections) {}

    void execute(GryFlux::DataPacket &packet, GryFlux::Context &ctx) override;

private:
    int processScale(const float *input,
                     int gridHeight,
                     int gridWidth,
                     int stride,
                     std::vector<float> &boxes,
                     std::vector<float> &scores,
                     std::vector<int> &classIds) const;
    static float calculateIoU(float left0, float top0, float right0, float bottom0,
                              float left1, float top1, float right1, float bottom1);
    void nms(int validCount,
             const std::vector<float> &boxes,
             const std::vector<int> &classIds,
             std::vector<int> &order,
             int classId) const;

    std::size_t inputSlot_ = 0;
    std::size_t outputSlot_ = 0;
    int classCount_ = 80;
    float confidenceThreshold_ = 0.25f;
    float nmsThreshold_ = 0.45f;
    std::size_t maxDetections_ = 128;
};

} // namespace GryFluxVision
