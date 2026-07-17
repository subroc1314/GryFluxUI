/*************************************************************************************************************************
 * GryFluxUI - 自定义图像节点
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "image/custom_image_nodes.h"

#include "framework/opencv/image_filter_node.h"

#include <cstdint>
#include <opencv2/imgproc.hpp>
#include <stdexcept>

namespace
{

struct BlurConfig
{
    int kernelSize = 3;
};

BlurConfig parseBlurConfig(const GryFlux::NodeParams &params)
{
    // 只在节点构造时校验一次，避免每个 packet 重复检查。
    BlurConfig config;
    config.kernelSize = static_cast<int>(params.getOr<int64_t>("kernel_size", 3));
    if (config.kernelSize <= 0 || config.kernelSize % 2 == 0)
    {
        throw std::runtime_error("kernel_size must be a positive odd integer");
    }
    return config;
}

void blurImage(const cv::Mat &src, cv::Mat &dst, const BlurConfig &config)
{
    if (src.empty())
    {
        dst.release();
        return;
    }
    cv::GaussianBlur(src, dst, cv::Size(config.kernelSize, config.kernelSize), 0.0);
}

} // 匿名命名空间

void registerCustomImageNodes(GryFlux::NodeRegistry &registry)
{
    GryFlux::registerImageFilterNode<BlurConfig>(
        registry,
        "custom.Blur",
        "Custom Blur",
        {GryFlux::makeIntParam("kernel_size", 3, 1, 31)},
        parseBlurConfig,
        blurImage,
        "Custom");
}
