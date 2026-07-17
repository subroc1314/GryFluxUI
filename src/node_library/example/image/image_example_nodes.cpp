/*************************************************************************************************************************
 * GryFluxUI - 图像示例节点
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "image/image_example_nodes.h"

#include "framework/opencv/image_filter_node.h"
#include "framework/slot_packet.h"

#include <cstdint>
#include <memory>
#include <opencv2/imgproc.hpp>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

class ImageInputNode : public GryFlux::NodeBase
{
public:
    ImageInputNode(size_t outSlot, int width, int height)
        : outSlot_(outSlot), width_(width), height_(height)
    {
    }

    void execute(GryFlux::DataPacket &packet, GryFlux::Context &) override
    {
        // 生成确定性图像内容，让示例能低成本校验输出。
        auto &slotPacket = static_cast<GryFlux::SlotPacket &>(packet);
        const uint8_t value = static_cast<uint8_t>(packet.getIdx() % 256);
        slotPacket.image(outSlot_) = cv::Mat(height_, width_, CV_8UC1, cv::Scalar(value));
    }

private:
    size_t outSlot_ = 0;
    int width_ = 0;
    int height_ = 0;
};

class ImageOutputNode : public GryFlux::NodeBase
{
public:
    ImageOutputNode(size_t inSlot, bool validateExpected, int deltaBeforeInvert)
        : inSlot_(inSlot), validateExpected_(validateExpected), deltaBeforeInvert_(deltaBeforeInvert)
    {
    }

    void execute(GryFlux::DataPacket &packet, GryFlux::Context &) override
    {
        // 校验是可选的，因此该节点也能作为通用图像输出节点。
        auto &slotPacket = static_cast<GryFlux::SlotPacket &>(packet);
        const auto &image = slotPacket.image(inSlot_);
        if (image.empty() || image.type() != CV_8UC1)
        {
            throw std::runtime_error("Output image is empty or has unexpected type");
        }

        if (!validateExpected_)
        {
            return;
        }

        const uint8_t expected = static_cast<uint8_t>(255 - ((packet.getIdx() % 256) + deltaBeforeInvert_));
        if (image.at<uint8_t>(0, 0) != expected)
        {
            throw std::runtime_error("Output image validation failed");
        }
    }

private:
    size_t inSlot_ = 0;
    bool validateExpected_ = false;
    int deltaBeforeInvert_ = 0;
};

struct AddConstConfig
{
    int delta = 0;
};

GryFlux::NodeDescriptor descriptor(const std::string &type,
                                   const std::string &displayName,
                                   std::vector<GryFlux::PortDesc> inputs,
                                   std::vector<GryFlux::PortDesc> outputs)
{
    GryFlux::NodeDescriptor desc;
    desc.type = type;
    desc.displayName = displayName;
    desc.category = "Image";
    desc.inputs = std::move(inputs);
    desc.outputs = std::move(outputs);
    return desc;
}

} // 匿名命名空间

void registerImageExampleNodes(GryFlux::NodeRegistry &registry)
{
    // 这些描述同时驱动 UI 节点面板和类型化槽位编译。
    auto inputDescriptor = descriptor("image.Input", "Image Input", {}, {GryFlux::imageOutputPort()});
    inputDescriptor.params = {
        GryFlux::makeIntParam("width", 16, 1, 4096),
        GryFlux::makeIntParam("height", 16, 1, 4096),
    };

    registry.registerNode(
        std::move(inputDescriptor),
        [](const GryFlux::NodeBuildContext &ctx) {
            const int width = static_cast<int>(ctx.params().getOr<int64_t>("width", 16));
            const int height = static_cast<int>(ctx.params().getOr<int64_t>("height", 16));
            return std::make_shared<ImageInputNode>(ctx.output("image").index, width, height);
        });

    GryFlux::registerImageFilterNode<AddConstConfig>(
        registry,
        "image.AddConst",
        "Image Add Const",
        {GryFlux::makeIntParam("delta", 0, 0, 255)},
        [](const GryFlux::NodeParams &params) {
            AddConstConfig config;
            config.delta = static_cast<int>(params.getOr<int64_t>("delta", 0));
            return config;
        },
        [](const cv::Mat &src, cv::Mat &dst, const AddConstConfig &config) {
            cv::add(src, cv::Scalar(config.delta), dst);
        });

    GryFlux::registerStatelessImageFilterNode(
        registry,
        "image.Invert",
        "Image Invert",
        [](const cv::Mat &src, cv::Mat &dst) {
            cv::bitwise_not(src, dst);
        });

    auto outputDescriptor = descriptor("image.Output", "Image Output", {GryFlux::imageInputPort()}, {});
    outputDescriptor.params = {
        GryFlux::makeBoolParam("validate_expected", false),
        GryFlux::makeIntParam("delta_before_invert", 0, 0, 255),
    };

    registry.registerNode(
        std::move(outputDescriptor),
        [](const GryFlux::NodeBuildContext &ctx) {
            const bool validateExpected = ctx.params().getOr<bool>("validate_expected", false);
            const int delta = static_cast<int>(ctx.params().getOr<int64_t>("delta_before_invert", 0));
            return std::make_shared<ImageOutputNode>(ctx.input("image").index, validateExpected, delta);
        });
}
