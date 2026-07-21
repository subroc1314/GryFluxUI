#include "tracking_pipeline_runtime.h"

#include "framework/pipeline_runtime.h"
#include "output/deepsort_video_consumer.h"
#include "source/video_file_source.h"

#include <memory>
#include <sstream>
#include <stdexcept>

namespace GryFluxTracking
{
namespace
{

const GryFlux::ConfigNode &findRoleNode(const GryFlux::GraphConfig &config, GryFlux::ConfigNodeRole role)
{
    for (const auto &node : config.nodes)
    {
        if (node.role == role) return node;
    }
    throw std::runtime_error("跟踪图缺少输入或输出节点");
}

} // namespace

bool isTrackingGraph(const GryFlux::CompiledGraph &compiled)
{
    for (const auto &node : compiled.config.nodes)
    {
        if (node.role == GryFlux::ConfigNodeRole::Input)
        {
            return node.type == "source.VideoFile.Input";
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
    if (input.type != "source.VideoFile.Input" || output.type != "output.DeepSORTVideo.Output")
    {
        throw std::runtime_error("跟踪图不支持输入输出组合: " + input.type + " -> " + output.type);
    }

    auto source = std::make_shared<GryFluxVision::VideoFileSource>(
        input.params.getOr<std::string>("path", "data/deepsort_dataset/crossroad.mp4"),
        compiled.slotCounts,
        packetCount);
    auto consumer = std::make_shared<GryFluxVision::DeepSortVideoConsumer>(
        output.params.getOr<std::string>("path", "output/yolox_deepsort.mp4"),
        source->fps(),
        source->width(),
        source->height(),
        static_cast<std::size_t>(output.params.getOr<int64_t>("feature_dimension", 512)),
        static_cast<float>(output.params.getOr<double>("max_cosine_distance", 0.4)),
        static_cast<int>(output.params.getOr<int64_t>("nn_budget", 100)),
        static_cast<int>(output.params.getOr<int64_t>("max_age", 30)),
        static_cast<int>(output.params.getOr<int64_t>("n_init", 3)));

    GryFlux::PipelineComponents components;
    components.source = source;
    components.resourcePool = contextRegistry.createResourcePool(compiled.requiredContextTypes,
                                                                  compiled.contextParams,
                                                                  compiled.contextTypesByResourceKey);
    components.consumer = consumer;
    components.packetCount = source->size();

    GryFlux::PipelineRuntime runtime(registry, contextRegistry);
    const auto stats = runtime.runCompiled(
        compiled,
        std::move(components),
        GryFlux::PipelineRunOptions{compiled.runtime.threadPoolSize, compiled.runtime.maxActivePackets});

    return {source->size(), consumer->written(), consumer->failed(), stats.durationMs, stats.throughputPps};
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

} // namespace GryFluxTracking
