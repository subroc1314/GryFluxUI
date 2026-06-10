#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 图像滤波节点
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 用于注册图像滤波节点的小型工具，端口为类型化图像端口。
 *************************************************************************************************************************/

#ifndef GRYFLUX_WITH_OPENCV
#error "framework/opencv/image_filter_node.h requires GRYFLUX_WITH_OPENCV"
#endif

#include "framework/graph/node_descriptor.h"
#include "framework/node_registry.h"
#include "framework/slot_packet.h"
#include <functional>
#include <memory>
#include <opencv2/core.hpp>
#include <string>
#include <utility>
#include <vector>

namespace GryFlux
{

struct EmptyImageFilterConfig
{
};

inline PortDesc imageInputPort(const std::string &name = "image")
{
    return PortDesc{name, PortType::Image, false};
}

inline PortDesc imageOutputPort(const std::string &name = "image")
{
    return PortDesc{name, PortType::Image, false};
}

inline NodeDescriptor makeImageFilterDescriptor(const std::string &type,
                                                const std::string &displayName,
                                                std::vector<ParamDesc> params = {},
                                                const std::string &category = "Image")
{
    NodeDescriptor desc;
    desc.type = type;
    desc.displayName = displayName;
    desc.category = category;
    desc.inputs = {imageInputPort()};
    desc.outputs = {imageOutputPort()};
    desc.params = std::move(params);
    return desc;
}

template<typename Config>
class ImageFilterNode : public NodeBase
{
public:
    using ProcessFn = std::function<void(const cv::Mat &, cv::Mat &, const Config &)>;

    ImageFilterNode(size_t inputSlot, size_t outputSlot, Config config, ProcessFn process)
        : inputSlot_(inputSlot),
          outputSlot_(outputSlot),
          config_(std::move(config)),
          process_(std::move(process))
    {
    }

    void execute(DataPacket &packet, Context &) override
    {
        // 槽位索引在编译期解析，执行时只访问类型化存储。
        auto &slotPacket = static_cast<SlotPacket &>(packet);
        process_(slotPacket.image(inputSlot_), slotPacket.image(outputSlot_), config_);
    }

private:
    size_t inputSlot_ = 0;
    size_t outputSlot_ = 0;
    Config config_;
    ProcessFn process_;
};

template<typename Config>
void registerImageFilterNode(NodeRegistry &registry,
                             NodeDescriptor descriptor,
                             std::function<Config(const NodeParams &)> parseConfig,
                             typename ImageFilterNode<Config>::ProcessFn process)
{
    // 工厂捕获已解析参数，让逐数据包执行不再分配配置对象。
    registry.registerNode(
        std::move(descriptor),
        [parseConfig = std::move(parseConfig), process = std::move(process)](const NodeBuildContext &ctx) {
            return std::make_shared<ImageFilterNode<Config>>(
                ctx.input("image").index,
                ctx.output("image").index,
                parseConfig(ctx.params()),
                process);
        });
}

template<typename Config>
void registerImageFilterNode(NodeRegistry &registry,
                             const std::string &type,
                             const std::string &displayName,
                             std::vector<ParamDesc> params,
                             std::function<Config(const NodeParams &)> parseConfig,
                             typename ImageFilterNode<Config>::ProcessFn process,
                             const std::string &category = "Image")
{
    registerImageFilterNode<Config>(
        registry,
        makeImageFilterDescriptor(type, displayName, std::move(params), category),
        std::move(parseConfig),
        std::move(process));
}

inline void registerStatelessImageFilterNode(NodeRegistry &registry,
                                             const std::string &type,
                                             const std::string &displayName,
                                             std::function<void(const cv::Mat &, cv::Mat &)> process,
                                             const std::string &category = "Image")
{
    registerImageFilterNode<EmptyImageFilterConfig>(
        registry,
        type,
        displayName,
        {},
        [](const NodeParams &) {
            return EmptyImageFilterConfig{};
        },
        [process = std::move(process)](const cv::Mat &src, cv::Mat &dst, const EmptyImageFilterConfig &) {
            process(src, dst);
        },
        category);
}

} // 命名空间 GryFlux
