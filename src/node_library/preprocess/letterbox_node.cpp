#include "preprocess/letterbox_node.h"

#include "common/vision_packet.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <stdexcept>

namespace GryFluxVision
{

void LetterboxNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    const auto &source = visionPacket.image(inputSlot_);
    if (source.empty())
    {
        throw std::runtime_error("Letterbox 预处理收到空图像");
    }

    cv::Mat rgb;
    cv::cvtColor(source, rgb, cv::COLOR_BGR2RGB);
    const float scale = std::min(static_cast<float>(modelWidth_) / source.cols,
                                 static_cast<float>(modelHeight_) / source.rows);
    const int resizedWidth = std::max(1, static_cast<int>(source.cols * scale));
    const int resizedHeight = std::max(1, static_cast<int>(source.rows * scale));
    const int xPad = (static_cast<int>(modelWidth_) - resizedWidth) / 2;
    const int yPad = (static_cast<int>(modelHeight_) - resizedHeight) / 2;

    cv::Mat resized;
    cv::resize(rgb, resized, cv::Size(resizedWidth, resizedHeight));
    cv::Mat letterbox(static_cast<int>(modelHeight_), static_cast<int>(modelWidth_), CV_8UC3,
                      cv::Scalar(paddingValue_, paddingValue_, paddingValue_));
    resized.copyTo(letterbox(cv::Rect(xPad, yPad, resizedWidth, resizedHeight)));
    if (!letterbox.isContinuous())
    {
        letterbox = letterbox.clone();
    }

    const std::size_t elementCount = modelWidth_ * modelHeight_ * 3;
    auto &tensor = visionPacket.tensor(outputSlot_);
    tensor.resize(elementCount);
    visionPacket.inputData.resize(elementCount);
    for (std::size_t i = 0; i < elementCount; ++i)
    {
        const auto value = letterbox.data[i];
        tensor[i] = static_cast<float>(value);
        visionPacket.inputData[i] = value;
    }

    visionPacket.modelWidth = modelWidth_;
    visionPacket.modelHeight = modelHeight_;
    visionPacket.resizedWidth = static_cast<std::size_t>(resizedWidth);
    visionPacket.resizedHeight = static_cast<std::size_t>(resizedHeight);
    visionPacket.scale = scale;
    visionPacket.xPad = xPad;
    visionPacket.yPad = yPad;
}

} // namespace GryFluxVision
