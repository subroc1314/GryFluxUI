#pragma once

#include "framework/slot_packet.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#ifdef GRYFLUX_HAS_OPENCV
#include <opencv2/core.hpp>
#endif

namespace GryFluxVision
{

enum class TensorLayout
{
    NCHW,
    NHWC,
    Unknown
};

struct InferenceTensor
{
    std::vector<float> data;
    std::vector<std::size_t> dims;
    TensorLayout layout = TensorLayout::Unknown;
    std::size_t channels = 0;
    std::size_t height = 0;
    std::size_t width = 0;
};

struct Detection
{
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
    int classId = -1;
    float confidence = 0.0f;
};

// 视觉节点共享的数据包只保存跨能力节点传递所需的图像和模型元数据。
class VisionPacket : public GryFlux::SlotPacket
{
public:
    VisionPacket(uint64_t idx, GryFlux::SlotCounts counts)
        : GryFlux::SlotPacket(idx, counts)
    {
        constexpr std::size_t kYoloXCandidateCount = 80 * 80 + 40 * 40 + 20 * 20;
        detectionResults.reserve(128);
        boxes.reserve(kYoloXCandidateCount * 4);
        scores.reserve(kYoloXCandidateCount);
        classIds.reserve(kYoloXCandidateCount);
    }

#ifdef GRYFLUX_HAS_OPENCV
    cv::Mat sourceImage;
    cv::Mat originalImage;
    cv::Mat segmentationMask;
#endif
    std::string imagePath;
    std::vector<std::uint8_t> inputData;
    std::vector<InferenceTensor> inferenceOutputs;
    std::vector<std::uint8_t> reidCropValidFlags;

    std::size_t modelWidth = 0;
    std::size_t modelHeight = 0;
    std::size_t resizedWidth = 0;
    std::size_t resizedHeight = 0;
    float scale = 1.0f;
    int xPad = 0;
    int yPad = 0;

    std::vector<Detection> detectionResults;
    std::vector<float> boxes;
    std::vector<float> scores;
    std::vector<int> classIds;

    std::size_t trackingDetectionSlot = 0;
    std::size_t trackingFeatureSlot = 0;
    bool trackingSlotsReady = false;
};

inline void writeDetectionsToSlot(const std::vector<Detection> &detections, std::vector<float> &slot)
{
    // 通用检测槽位使用 [left, top, right, bottom, class_id, confidence] 编码。
    slot.clear();
    slot.reserve(detections.size() * 6);
    for (const auto &detection : detections)
    {
        slot.push_back(static_cast<float>(detection.left));
        slot.push_back(static_cast<float>(detection.top));
        slot.push_back(static_cast<float>(detection.right));
        slot.push_back(static_cast<float>(detection.bottom));
        slot.push_back(static_cast<float>(detection.classId));
        slot.push_back(detection.confidence);
    }
}

} // namespace GryFluxVision
