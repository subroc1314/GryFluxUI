#include "postprocess/semantic_argmax_node.h"

#include "common/vision_packet.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <stdexcept>

namespace GryFluxVision
{

void SemanticArgmaxNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    if (visionPacket.tensor(inputSlot_).empty() || visionPacket.inferenceOutputs.empty())
    {
        throw std::runtime_error("语义分割后处理没有收到推理输出");
    }
    const auto &output = visionPacket.inferenceOutputs.front();
    if (output.data.empty() || output.dims.size() < 4)
    {
        throw std::runtime_error("语义分割输出张量与类别数不匹配");
    }

    TensorLayout layout = TensorLayout::Unknown;
    std::size_t height = 0;
    std::size_t width = 0;
    std::size_t channels = 0;
    // 部分 RKNN 模型的 fmt 标记与 dims 排列不一致，类别轴比 fmt 更可靠。
    if (output.dims[3] == static_cast<std::size_t>(classCount_))
    {
        layout = TensorLayout::NHWC;
        height = output.dims[1];
        width = output.dims[2];
        channels = output.dims[3];
    }
    else if (output.dims[1] == static_cast<std::size_t>(classCount_))
    {
        layout = TensorLayout::NCHW;
        channels = output.dims[1];
        height = output.dims[2];
        width = output.dims[3];
    }
    if (height == 0 || width == 0 || channels < static_cast<std::size_t>(classCount_))
    {
        throw std::runtime_error("语义分割输出中未找到与 class_count 匹配的通道轴");
    }

    cv::Mat mask(static_cast<int>(height), static_cast<int>(width), CV_8UC1);
    for (std::size_t y = 0; y < height; ++y)
    {
        auto *maskRow = mask.ptr<std::uint8_t>(static_cast<int>(y));
        for (std::size_t x = 0; x < width; ++x)
        {
            auto valueAt = [&](int classId) {
                if (layout == TensorLayout::NHWC)
                {
                    return output.data[(y * width + x) * channels +
                                       static_cast<std::size_t>(classId)];
                }
                if (layout == TensorLayout::NCHW)
                {
                    return output.data[(static_cast<std::size_t>(classId) * height + y) *
                                           width +
                                       x];
                }
                throw std::runtime_error("语义分割输出布局必须是 NHWC 或 NCHW");
            };

            int bestClass = 0;
            float bestScore = valueAt(0);
            for (int classId = 1; classId < classCount_; ++classId)
            {
                const float score = valueAt(classId);
                if (score > bestScore)
                {
                    bestScore = score;
                    bestClass = classId;
                }
            }
            maskRow[x] = static_cast<std::uint8_t>(bestClass);
        }
    }

    cv::Mat modelMask;
    cv::resize(mask,
               modelMask,
               cv::Size(static_cast<int>(visionPacket.modelWidth), static_cast<int>(visionPacket.modelHeight)),
               0,
               0,
               cv::INTER_NEAREST);

    const int cropX = std::clamp(visionPacket.xPad, 0, std::max(0, modelMask.cols - 1));
    const int cropY = std::clamp(visionPacket.yPad, 0, std::max(0, modelMask.rows - 1));
    const int cropWidth = std::clamp(static_cast<int>(visionPacket.resizedWidth), 1, modelMask.cols - cropX);
    const int cropHeight = std::clamp(static_cast<int>(visionPacket.resizedHeight), 1, modelMask.rows - cropY);
    const cv::Mat cropped = modelMask(cv::Rect(cropX, cropY, cropWidth, cropHeight));
    cv::resize(cropped,
               visionPacket.segmentationMask,
               visionPacket.originalImage.size(),
               0,
               0,
               cv::INTER_NEAREST);
    visionPacket.image(outputSlot_) = visionPacket.segmentationMask;
}

} // namespace GryFluxVision
