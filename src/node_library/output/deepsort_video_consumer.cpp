#include "output/deepsort_video_consumer.h"

#include "common/vision_packet.h"
#include "utils/logger.h"

#include <Eigen/Core>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <utility>

namespace GryFluxVision
{
namespace
{

double normalizedFps(double fps)
{
    return std::isfinite(fps) && fps > 0.0 ? fps : 25.0;
}

} // namespace

DeepSortVideoConsumer::DeepSortVideoConsumer(std::string outputPath,
                                             double fps,
                                             int width,
                                             int height,
                                             std::size_t featureDimension,
                                             float maxCosineDistance,
                                             int nnBudget,
                                             int maxAge,
                                             int nInit)
    : featureDimension_(featureDimension),
      tracker_(maxCosineDistance, nnBudget, maxAge, nInit)
{
    if (featureDimension_ != static_cast<std::size_t>(kFeatureDim))
    {
        throw std::runtime_error("当前 DeepSORT 实现要求 ReID 特征维度为 512");
    }
    const std::filesystem::path path(std::move(outputPath));
    if (path.has_parent_path())
    {
        std::filesystem::create_directories(path.parent_path());
    }
    writer_.open(path.string(),
                 cv::VideoWriter::fourcc('m', 'p', '4', 'v'),
                 normalizedFps(fps),
                 cv::Size(width, height));
    if (!writer_.isOpened())
    {
        throw std::runtime_error("无法创建跟踪输出视频: " + path.string());
    }
    LOG.info("DeepSORT 视频输出: path=%s fps=%.2f size=%dx%d",
             path.string().c_str(), normalizedFps(fps), width, height);
}

DeepSortVideoConsumer::~DeepSortVideoConsumer()
{
    writer_.release();
}

void DeepSortVideoConsumer::consume(std::unique_ptr<GryFlux::DataPacket> packet)
{
    enqueue(std::move(packet));
}

void DeepSortVideoConsumer::consumeFailed(std::unique_ptr<GryFlux::DataPacket> packet)
{
    enqueue(std::move(packet));
}

void DeepSortVideoConsumer::enqueue(std::unique_ptr<GryFlux::DataPacket> packet)
{
    if (!packet)
    {
        return;
    }
    pending_[packet->getIdx()] = std::move(packet);
    drainReadyFrames();
}

void DeepSortVideoConsumer::drainReadyFrames()
{
    while (true)
    {
        auto it = pending_.find(expectedFrame_);
        if (it == pending_.end())
        {
            return;
        }
        auto packet = std::move(it->second);
        pending_.erase(it);
        if (packet->isFailed())
        {
            ++failed_;
        }
        else
        {
            processFrame(*packet);
        }
        ++expectedFrame_;
    }
}

void DeepSortVideoConsumer::processFrame(GryFlux::DataPacket &packet)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    if (!visionPacket.trackingSlotsReady || visionPacket.originalImage.empty())
    {
        ++failed_;
        return;
    }
    const auto &detections = visionPacket.GryFlux::SlotPacket::detections(
        visionPacket.trackingDetectionSlot);
    const auto &features = visionPacket.tensor(visionPacket.trackingFeatureSlot);
    const std::size_t detectionCount = detections.size() / 6;
    const std::size_t featureCount = features.size() / featureDimension_;
    const std::size_t usableCount = std::min(detectionCount, featureCount);

    DETECTIONS trackerInput;
    trackerInput.reserve(usableCount);
    for (std::size_t index = 0; index < usableCount; ++index)
    {
        const std::size_t detectionOffset = index * 6;
        const std::size_t featureOffset = index * featureDimension_;
        FEATURE feature = Eigen::Map<const FEATURE>(features.data() + featureOffset);
        if (!feature.allFinite() || feature.squaredNorm() <= 1e-12f)
        {
            continue;
        }
        DETECTBOX box;
        box << detections[detectionOffset],
            detections[detectionOffset + 1],
            detections[detectionOffset + 2] - detections[detectionOffset],
            detections[detectionOffset + 3] - detections[detectionOffset + 1];
        trackerInput.emplace_back(box, detections[detectionOffset + 5], feature);
    }

    const auto tracks = tracker_.update(trackerInput);
    cv::Mat frame = visionPacket.originalImage.clone();
    for (const auto &track : tracks)
    {
        const auto tlwh = track.to_tlwh();
        const cv::Rect rectangle(static_cast<int>(tlwh(0)),
                                 static_cast<int>(tlwh(1)),
                                 std::max(1, static_cast<int>(tlwh(2))),
                                 std::max(1, static_cast<int>(tlwh(3))));
        cv::rectangle(frame, rectangle, cv::Scalar(0, 255, 0), 2);
        cv::putText(frame,
                    "ID: " + std::to_string(track.track_id),
                    cv::Point(rectangle.x, std::max(0, rectangle.y - 5)),
                    cv::FONT_HERSHEY_SIMPLEX,
                    0.6,
                    cv::Scalar(0, 255, 0),
                    2);
    }
    writer_.write(frame);
    ++written_;
}

} // namespace GryFluxVision
