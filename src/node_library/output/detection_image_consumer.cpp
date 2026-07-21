#include "output/detection_image_consumer.h"

#include "common/vision_packet.h"
#include "utils/logger.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace GryFluxVision
{
namespace
{

const char *const kCocoNames[] = {
    "person", "bicycle", "car", "motorcycle", "airplane", "bus", "train", "truck", "boat", "traffic light",
    "fire hydrant", "stop sign", "parking meter", "bench", "bird", "cat", "dog", "horse", "sheep", "cow",
    "elephant", "bear", "zebra", "giraffe", "backpack", "umbrella", "handbag", "tie", "suitcase", "frisbee",
    "skis", "snowboard", "sports ball", "kite", "baseball bat", "baseball glove", "skateboard", "surfboard",
    "tennis racket", "bottle", "wine glass", "cup", "fork", "knife", "spoon", "bowl", "banana", "apple",
    "sandwich", "orange", "broccoli", "carrot", "hot dog", "pizza", "donut", "cake", "chair", "couch",
    "potted plant", "bed", "dining table", "toilet", "tv", "laptop", "mouse", "remote", "keyboard", "cell phone",
    "microwave", "oven", "toaster", "sink", "refrigerator", "book", "clock", "vase", "scissors", "teddy bear",
    "hair drier", "toothbrush"};

std::string className(int classId)
{
    constexpr int count = static_cast<int>(sizeof(kCocoNames) / sizeof(kCocoNames[0]));
    return classId >= 0 && classId < count ? kCocoNames[classId] : "class_" + std::to_string(classId);
}

cv::Scalar color(int classId)
{
    static const cv::Scalar colors[] = {
        {255, 56, 56}, {255, 157, 151}, {255, 112, 31}, {255, 178, 29}, {207, 210, 49},
        {72, 249, 10}, {146, 204, 23}, {61, 219, 134}, {26, 147, 52}, {0, 212, 187},
        {44, 153, 168}, {0, 194, 255}, {52, 69, 147}, {100, 115, 255}, {0, 24, 236},
        {132, 56, 255}, {82, 0, 133}, {203, 56, 255}, {255, 149, 200}, {255, 55, 199}};
    return colors[(classId < 0 ? 0 : classId) % (sizeof(colors) / sizeof(colors[0]))];
}

void drawDetections(cv::Mat &image, const std::vector<Detection> &detections)
{
    for (const auto &detection : detections)
    {
        const auto boxColor = color(detection.classId);
        cv::rectangle(image,
                      cv::Point(detection.left, detection.top),
                      cv::Point(detection.right, detection.bottom),
                      boxColor,
                      2);
        std::ostringstream label;
        label << className(detection.classId) << " " << std::fixed << std::setprecision(2)
              << detection.confidence;
        int baseline = 0;
        const auto size = cv::getTextSize(label.str(), cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &baseline);
        const int top = std::max(detection.top, size.height + 6);
        cv::rectangle(image,
                      cv::Point(detection.left, top - size.height - 6),
                      cv::Point(detection.left + size.width + 4, top),
                      boxColor,
                      -1);
        cv::putText(image,
                    label.str(),
                    cv::Point(detection.left + 2, top - 4),
                    cv::FONT_HERSHEY_SIMPLEX,
                    0.5,
                    cv::Scalar(255, 255, 255),
                    1);
    }
}

} // namespace

DetectionImageConsumer::DetectionImageConsumer(std::string outputDirectory)
    : outputDirectory_(std::filesystem::path(std::move(outputDirectory)) / "images")
{
    if (outputDirectory_.empty())
    {
        throw std::runtime_error("检测结果输出目录为空");
    }
    std::filesystem::create_directories(outputDirectory_);
}

void DetectionImageConsumer::consume(std::unique_ptr<GryFlux::DataPacket> packet)
{
    if (!packet) return;
    auto &visionPacket = static_cast<VisionPacket &>(*packet);
    if (visionPacket.originalImage.empty())
    {
        failed_.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    cv::Mat output = visionPacket.originalImage.clone();
    drawDetections(output, visionPacket.detectionResults);
    const std::string stem = visionPacket.imagePath.empty()
                                 ? "detection_" + std::to_string(visionPacket.getIdx())
                                 : std::filesystem::path(visionPacket.imagePath).stem().string();
    if (!cv::imwrite((outputDirectory_ / (stem + ".jpg")).string(), output))
    {
        failed_.fetch_add(1, std::memory_order_relaxed);
        LOG.error("写入检测结果失败: %s", stem.c_str());
        return;
    }
    written_.fetch_add(1, std::memory_order_relaxed);
}

void DetectionImageConsumer::consumeFailed(std::unique_ptr<GryFlux::DataPacket>)
{
    failed_.fetch_add(1, std::memory_order_relaxed);
}

} // namespace GryFluxVision
