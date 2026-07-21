#include "runtime/vision_pipeline_runtime.h"

#include "framework/pipeline_runtime.h"
#include "output/detection_image_consumer.h"
#include "output/result_consumer.h"
#include "output/segmentation_image_consumer.h"
#include "source/image_directory_source.h"
#ifdef GRYFLUX_HAS_TRACKING
#include "output/deepsort_video_consumer.h"
#include "source/video_file_source.h"
#endif

#include <memory>
#include <sstream>
#include <stdexcept>

namespace GryFluxVision
{
namespace
{

const GryFlux::ConfigNode &findRoleNode(const GryFlux::GraphConfig &config, GryFlux::ConfigNodeRole role)
{
    for (const auto &node : config.nodes)
    {
        if (node.role == role) return node;
    }
    throw std::runtime_error("视觉图缺少输入或输出节点");
}

std::shared_ptr<ResultConsumer> createImageConsumer(const GryFlux::ConfigNode &output)
{
    const auto directory = output.params.getOr<std::string>("directory", "output");
    if (output.type == "output.DetectionDirectory.Output")
    {
        return std::make_shared<DetectionImageConsumer>(directory);
    }
    if (output.type == "output.SegmentationDirectory.Output")
    {
        return std::make_shared<SegmentationImageConsumer>(
            directory,
            output.params.getOr<double>("overlay_alpha", 0.4));
    }
    throw std::runtime_error("图片目录图不支持输出节点类型: " + output.type);
}

} // namespace

bool isVisionGraph(const GryFlux::CompiledGraph &compiled)
{
    for (const auto &node : compiled.config.nodes)
    {
        if (node.role == GryFlux::ConfigNodeRole::Input)
        {
            return node.type == "source.ImageDirectory.Input" ||
                   node.type == "source.VideoFile.Input";
        }
    }
    return false;
}

RunResult runFromCompiled(const GryFlux::NodeRegistry &registry,
                          const GryFlux::ContextRegistry &contextRegistry,
                          const GryFlux::CompiledGraph &compiled,
                          std::size_t packetCount)
{
    const auto &input = findRoleNode(compiled.config, GryFlux::ConfigNodeRole::Input);
    const auto &output = findRoleNode(compiled.config, GryFlux::ConfigNodeRole::Output);
    std::shared_ptr<GryFlux::DataSource> source;
    std::shared_ptr<ResultConsumer> consumer;
    std::size_t sourceSize = 0;
    if (input.type == "source.ImageDirectory.Input")
    {
        auto imageSource = std::make_shared<ImageDirectorySource>(
            input.params.getOr<std::string>("directory", "data/dataset"),
            compiled.slotCounts,
            packetCount);
        sourceSize = imageSource->size();
        source = std::move(imageSource);
        consumer = createImageConsumer(output);
    }
#ifdef GRYFLUX_HAS_TRACKING
    else if (input.type == "source.VideoFile.Input" && output.type == "output.DeepSORTVideo.Output")
    {
        auto videoSource = std::make_shared<VideoFileSource>(
            input.params.getOr<std::string>("path", "data/deepsort_dataset/crossroad.mp4"),
            compiled.slotCounts,
            packetCount);
        sourceSize = videoSource->size();
        consumer = std::make_shared<DeepSortVideoConsumer>(
            output.params.getOr<std::string>("path", "output/yolox_deepsort.mp4"),
            videoSource->fps(),
            videoSource->width(),
            videoSource->height(),
            static_cast<std::size_t>(output.params.getOr<int64_t>("feature_dimension", 512)),
            static_cast<float>(output.params.getOr<double>("max_cosine_distance", 0.4)),
            static_cast<int>(output.params.getOr<int64_t>("nn_budget", 100)),
            static_cast<int>(output.params.getOr<int64_t>("max_age", 30)),
            static_cast<int>(output.params.getOr<int64_t>("n_init", 3)));
        source = std::move(videoSource);
    }
#endif
    else
    {
        throw std::runtime_error("视觉图不支持输入输出组合: " + input.type + " -> " + output.type);
    }
    GryFlux::PipelineComponents components;
    components.source = source;
    components.resourcePool = contextRegistry.createResourcePool(compiled.requiredContextTypes,
                                                                  compiled.contextParams);
    components.consumer = consumer;
    components.packetCount = sourceSize;

    GryFlux::PipelineRuntime runtime(registry, contextRegistry);
    const auto stats = runtime.runCompiled(
        compiled,
        std::move(components),
        GryFlux::PipelineRunOptions{compiled.runtime.threadPoolSize, compiled.runtime.maxActivePackets});

    RunResult result;
    result.packets = sourceSize;
    result.written = consumer->written();
    result.failed = consumer->failed();
    result.durationMs = stats.durationMs;
    result.throughputPps = stats.throughputPps;
    return result;
}

std::string runResultToJson(const RunResult &result)
{
    std::ostringstream output;
    output << "{\"ok\": true, \"packets\": " << result.packets
           << ", \"written\": " << result.written
           << ", \"failed\": " << result.failed
           << ", \"duration_ms\": " << result.durationMs
           << ", \"throughput_pps\": " << result.throughputPps << "}";
    return output.str();
}

} // namespace GryFluxVision
