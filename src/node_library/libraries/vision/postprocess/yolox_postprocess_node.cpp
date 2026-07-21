#include "postprocess/yolox_postprocess_node.h"

#include "common/vision_packet.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>
#include <stdexcept>

namespace GryFluxVision
{
namespace
{

int clampCoordinate(float value, int maximum)
{
    return static_cast<int>(std::clamp(value, 0.0f, static_cast<float>(maximum)));
}

} // namespace

void YoloXPostprocessNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    if (visionPacket.tensor(inputSlot_).empty() || visionPacket.inferenceOutputs.empty())
    {
        throw std::runtime_error("YOLOX 后处理没有收到推理输出");
    }

    visionPacket.boxes.clear();
    visionPacket.scores.clear();
    visionPacket.classIds.clear();
    int validCount = 0;
    for (const auto &output : visionPacket.inferenceOutputs)
    {
        if (output.layout != TensorLayout::NCHW || output.width == 0 || output.height == 0)
        {
            throw std::runtime_error("YOLOX 输出必须是 NCHW 空间张量");
        }
        const std::size_t requiredElements =
            static_cast<std::size_t>(5 + classCount_) * output.height * output.width;
        if (output.data.size() < requiredElements || output.channels != static_cast<std::size_t>(5 + classCount_))
        {
            throw std::runtime_error("YOLOX 输出张量小于配置的类别数");
        }
        const int stride = static_cast<int>(visionPacket.modelWidth / output.width);
        if (stride <= 0 || visionPacket.modelWidth % output.width != 0)
        {
            throw std::runtime_error("YOLOX 输出网格与模型尺寸不兼容");
        }
        validCount += processScale(output.data.data(),
                                   static_cast<int>(output.height),
                                   static_cast<int>(output.width),
                                   stride,
                                   visionPacket.boxes,
                                   visionPacket.scores,
                                   visionPacket.classIds);
    }

    visionPacket.detectionResults.clear();
    if (validCount <= 0)
    {
        writeDetectionsToSlot(visionPacket.detectionResults,
                              visionPacket.GryFlux::SlotPacket::detections(outputSlot_));
        return;
    }

    std::vector<int> order(static_cast<std::size_t>(validCount));
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&visionPacket](int left, int right) {
        return visionPacket.scores[static_cast<std::size_t>(left)] >
               visionPacket.scores[static_cast<std::size_t>(right)];
    });
    const std::set<int> classes(visionPacket.classIds.begin(), visionPacket.classIds.end());
    for (const int classId : classes)
    {
        nms(validCount, visionPacket.boxes, visionPacket.classIds, order, classId);
    }

    for (const int index : order)
    {
        if (index < 0 || visionPacket.detectionResults.size() >= maxDetections_)
        {
            continue;
        }
        const auto offset = static_cast<std::size_t>(index) * 4;
        const float left = visionPacket.boxes[offset] - static_cast<float>(visionPacket.xPad);
        const float top = visionPacket.boxes[offset + 1] - static_cast<float>(visionPacket.yPad);
        const float right = left + visionPacket.boxes[offset + 2];
        const float bottom = top + visionPacket.boxes[offset + 3];

        Detection detection;
        detection.left = clampCoordinate(left / visionPacket.scale, visionPacket.originalImage.cols);
        detection.top = clampCoordinate(top / visionPacket.scale, visionPacket.originalImage.rows);
        detection.right = clampCoordinate(right / visionPacket.scale, visionPacket.originalImage.cols);
        detection.bottom = clampCoordinate(bottom / visionPacket.scale, visionPacket.originalImage.rows);
        detection.classId = visionPacket.classIds[static_cast<std::size_t>(index)];
        detection.confidence = visionPacket.scores[static_cast<std::size_t>(index)];
        visionPacket.detectionResults.push_back(detection);
    }
    writeDetectionsToSlot(visionPacket.detectionResults,
                          visionPacket.GryFlux::SlotPacket::detections(outputSlot_));
}

int YoloXPostprocessNode::processScale(const float *input,
                                       int gridHeight,
                                       int gridWidth,
                                       int stride,
                                       std::vector<float> &boxes,
                                       std::vector<float> &scores,
                                       std::vector<int> &classIds) const
{
    const int gridLength = gridHeight * gridWidth;
    int validCount = 0;
    for (int row = 0; row < gridHeight; ++row)
    {
        for (int column = 0; column < gridWidth; ++column)
        {
            const int offset = row * gridWidth + column;
            const float objectness = input[4 * gridLength + offset];
            if (objectness < confidenceThreshold_) continue;

            const float centerX = (input[offset] + column) * stride;
            const float centerY = (input[gridLength + offset] + row) * stride;
            const float width = std::exp(input[2 * gridLength + offset]) * stride;
            const float height = std::exp(input[3 * gridLength + offset]) * stride;
            int bestClass = 0;
            float bestProbability = input[5 * gridLength + offset];
            for (int classId = 1; classId < classCount_; ++classId)
            {
                const float probability = input[(5 + classId) * gridLength + offset];
                if (probability > bestProbability)
                {
                    bestProbability = probability;
                    bestClass = classId;
                }
            }
            const float confidence = objectness * bestProbability;
            if (confidence < confidenceThreshold_) continue;

            scores.push_back(confidence);
            classIds.push_back(bestClass);
            boxes.push_back(centerX - width * 0.5f);
            boxes.push_back(centerY - height * 0.5f);
            boxes.push_back(width);
            boxes.push_back(height);
            ++validCount;
        }
    }
    return validCount;
}

float YoloXPostprocessNode::calculateIoU(float left0, float top0, float right0, float bottom0,
                                         float left1, float top1, float right1, float bottom1)
{
    const float left = std::max(left0, left1);
    const float top = std::max(top0, top1);
    const float right = std::min(right0, right1);
    const float bottom = std::min(bottom0, bottom1);
    const float intersection = std::max(0.0f, right - left + 1.0f) *
                               std::max(0.0f, bottom - top + 1.0f);
    const float area0 = std::max(0.0f, right0 - left0 + 1.0f) *
                        std::max(0.0f, bottom0 - top0 + 1.0f);
    const float area1 = std::max(0.0f, right1 - left1 + 1.0f) *
                        std::max(0.0f, bottom1 - top1 + 1.0f);
    const float unionArea = area0 + area1 - intersection;
    return unionArea > 0.0f ? intersection / unionArea : 0.0f;
}

void YoloXPostprocessNode::nms(int validCount,
                               const std::vector<float> &boxes,
                               const std::vector<int> &classIds,
                               std::vector<int> &order,
                               int classId) const
{
    for (int i = 0; i < validCount; ++i)
    {
        const int first = order[static_cast<std::size_t>(i)];
        if (first < 0 || classIds[static_cast<std::size_t>(first)] != classId) continue;
        for (int j = i + 1; j < validCount; ++j)
        {
            const int second = order[static_cast<std::size_t>(j)];
            if (second < 0 || classIds[static_cast<std::size_t>(second)] != classId) continue;
            const auto a = static_cast<std::size_t>(first) * 4;
            const auto b = static_cast<std::size_t>(second) * 4;
            if (calculateIoU(boxes[a], boxes[a + 1], boxes[a] + boxes[a + 2], boxes[a + 1] + boxes[a + 3],
                             boxes[b], boxes[b + 1], boxes[b] + boxes[b + 2], boxes[b + 1] + boxes[b + 3]) >
                nmsThreshold_)
            {
                order[static_cast<std::size_t>(j)] = -1;
            }
        }
    }
}

} // namespace GryFluxVision
