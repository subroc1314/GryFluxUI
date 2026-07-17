/*************************************************************************************************************************
 * GryFluxUI - 管线运行封装
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/pipeline_runtime.h"
#include "framework/async_pipeline.h"
#include "framework/graph_config_loader.h"
#include <chrono>
#include <stdexcept>
#include <utility>

namespace GryFlux
{

PipelineRuntime::PipelineRuntime(const NodeRegistry &registry, const ContextRegistry &contextRegistry)
    : registry_(registry), contextRegistry_(contextRegistry)
{
}

CompiledGraph PipelineRuntime::compileJson(const std::string &graphJson) const
{
    GraphCompiler compiler(registry_, contextRegistry_);
    return compiler.compile(GraphConfigLoader::loadJsonString(graphJson));
}

PipelineRunStats PipelineRuntime::runCompiled(const CompiledGraph &compiled,
                                              PipelineComponents components,
                                              PipelineRunOptions options) const
{
    // 这里校验边界对象，图内部结构已由图编译器检查。
    if (!components.source)
    {
        throw std::runtime_error("PipelineRuntime requires a non-null DataSource");
    }
    if (!components.resourcePool)
    {
        throw std::runtime_error("PipelineRuntime requires a non-null ResourcePool");
    }
    if (!components.consumer)
    {
        throw std::runtime_error("PipelineRuntime requires a non-null DataConsumer");
    }
    if (!compiled.graphTemplate)
    {
        throw std::runtime_error("PipelineRuntime requires a compiled GraphTemplate");
    }

    AsyncPipeline pipeline(components.source,
                           compiled.graphTemplate,
                           components.resourcePool,
                           components.consumer,
                           options.threadPoolSize,
                           options.maxActivePackets);

    // 计时逻辑放在异步管线外侧，避免改动既有运行时。
    const auto start = std::chrono::steady_clock::now();
    pipeline.run();
    const auto end = std::chrono::steady_clock::now();
    const auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    PipelineRunStats stats;
    stats.packets = components.packetCount;
    stats.durationMs = duration.count();
    stats.throughputPps = duration.count() > 0
                              ? (1000.0 * static_cast<double>(components.packetCount) / duration.count())
                              : 0.0;
    return stats;
}

PipelineRunStats PipelineRuntime::runJson(
    const std::string &graphJson,
    const std::function<PipelineComponents(const CompiledGraph &)> &componentFactory,
    PipelineRunOptions options) const
{
    if (!componentFactory)
    {
        throw std::runtime_error("PipelineRuntime requires a component factory");
    }

    auto compiled = compileJson(graphJson);
    auto components = componentFactory(compiled);
    return runCompiled(compiled, std::move(components), options);
}

} // 命名空间 GryFlux
