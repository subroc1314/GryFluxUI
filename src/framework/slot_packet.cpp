/*************************************************************************************************************************
 * GryFluxUI - 槽位数据包
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/slot_packet.h"

namespace GryFlux
{

SlotPacket::SlotPacket(uint64_t idx, SlotCounts counts)
    : idx_(idx), counts_(counts)
{
    // 按图编译器计算出的槽位数量精确分配存储。
    images_.resize(counts_.images);
    tensors_.resize(counts_.tensors);
    detections_.resize(counts_.detections);
    tracks_.resize(counts_.tracks);
    metadata_.resize(counts_.metadata);
    scalars_.resize(counts_.scalars);
}

#ifdef GRYFLUX_HAS_OPENCV
cv::Mat &SlotPacket::image(size_t idx)
{
    auto &value = checkedAt(images_, idx, "image");
    if (!value.has_value())
    {
        value.emplace<cv::Mat>();
    }
    auto *image = std::any_cast<cv::Mat>(&value);
    if (image == nullptr)
    {
        throw std::runtime_error("Image slot contains an incompatible value");
    }
    return *image;
}

const cv::Mat &SlotPacket::image(size_t idx) const
{
    const auto &value = checkedAt(images_, idx, "image");
    const auto *image = std::any_cast<cv::Mat>(&value);
    if (image == nullptr)
    {
        throw std::runtime_error("Image slot is empty or contains an incompatible value");
    }
    return *image;
}
#endif

std::vector<float> &SlotPacket::tensor(size_t idx)
{
    return checkedAt(tensors_, idx, "tensor");
}

const std::vector<float> &SlotPacket::tensor(size_t idx) const
{
    return checkedAt(tensors_, idx, "tensor");
}

std::vector<float> &SlotPacket::detections(size_t idx)
{
    return checkedAt(detections_, idx, "detections");
}

const std::vector<float> &SlotPacket::detections(size_t idx) const
{
    return checkedAt(detections_, idx, "detections");
}

std::vector<float> &SlotPacket::tracks(size_t idx)
{
    return checkedAt(tracks_, idx, "tracks");
}

const std::vector<float> &SlotPacket::tracks(size_t idx) const
{
    return checkedAt(tracks_, idx, "tracks");
}

std::unordered_map<std::string, std::string> &SlotPacket::metadata(size_t idx)
{
    return checkedAt(metadata_, idx, "metadata");
}

const std::unordered_map<std::string, std::string> &SlotPacket::metadata(size_t idx) const
{
    return checkedAt(metadata_, idx, "metadata");
}

double &SlotPacket::scalar(size_t idx)
{
    return checkedAt(scalars_, idx, "scalar");
}

const double &SlotPacket::scalar(size_t idx) const
{
    return checkedAt(scalars_, idx, "scalar");
}

} // 命名空间 GryFlux
