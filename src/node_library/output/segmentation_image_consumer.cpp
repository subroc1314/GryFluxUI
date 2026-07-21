#include "output/segmentation_image_consumer.h"

#include "common/vision_packet.h"
#include "utils/logger.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <stdexcept>

namespace GryFluxVision
{
namespace
{

cv::Vec3b vocColor(std::uint8_t classId)
{
    std::uint8_t value = classId;
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
    for (int bit = 0; bit < 8; ++bit)
    {
        red |= static_cast<std::uint8_t>((value & 1u) << (7 - bit));
        green |= static_cast<std::uint8_t>(((value >> 1u) & 1u) << (7 - bit));
        blue |= static_cast<std::uint8_t>(((value >> 2u) & 1u) << (7 - bit));
        value >>= 3u;
    }
    return {blue, green, red};
}

cv::Mat colorizeVocMask(const cv::Mat &mask)
{
    cv::Mat result(mask.size(), CV_8UC3);
    for (int y = 0; y < mask.rows; ++y)
    {
        const auto *source = mask.ptr<std::uint8_t>(y);
        auto *target = result.ptr<cv::Vec3b>(y);
        for (int x = 0; x < mask.cols; ++x)
        {
            target[x] = vocColor(source[x]);
        }
    }
    return result;
}

} // namespace

SegmentationImageConsumer::SegmentationImageConsumer(std::string outputDirectory, double overlayAlpha)
    : overlayDirectory_(std::filesystem::path(outputDirectory) / "overlay"),
      maskDirectory_(std::filesystem::path(std::move(outputDirectory)) / "mask"),
      overlayAlpha_(std::clamp(overlayAlpha, 0.0, 1.0))
{
    std::filesystem::create_directories(overlayDirectory_);
    std::filesystem::create_directories(maskDirectory_);
}

void SegmentationImageConsumer::consume(std::unique_ptr<GryFlux::DataPacket> packet)
{
    if (!packet) return;
    auto &visionPacket = static_cast<VisionPacket &>(*packet);
    if (visionPacket.originalImage.empty() || visionPacket.segmentationMask.empty())
    {
        failed_.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    const cv::Mat colorMask = colorizeVocMask(visionPacket.segmentationMask);
    cv::Mat overlay;
    cv::addWeighted(visionPacket.originalImage,
                    1.0 - overlayAlpha_,
                    colorMask,
                    overlayAlpha_,
                    0.0,
                    overlay);
    const std::string stem = visionPacket.imagePath.empty()
                                 ? "segmentation_" + std::to_string(visionPacket.getIdx())
                                 : std::filesystem::path(visionPacket.imagePath).stem().string();
    const bool overlayWritten = cv::imwrite((overlayDirectory_ / (stem + ".jpg")).string(), overlay);
    const bool maskWritten = cv::imwrite((maskDirectory_ / (stem + ".png")).string(), colorMask);
    if (!overlayWritten || !maskWritten)
    {
        failed_.fetch_add(1, std::memory_order_relaxed);
        LOG.error("写入分割结果失败: %s", stem.c_str());
        return;
    }
    written_.fetch_add(1, std::memory_order_relaxed);
}

void SegmentationImageConsumer::consumeFailed(std::unique_ptr<GryFlux::DataPacket>)
{
    failed_.fetch_add(1, std::memory_order_relaxed);
}

} // namespace GryFluxVision
