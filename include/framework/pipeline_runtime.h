#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 管线运行封装
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 编译界面图配置并运行既有异步管线的轻量封装。
 *************************************************************************************************************************/

#include "framework/data_consumer.h"
#include "framework/data_source.h"
#include "framework/context_registry.h"
#include "framework/graph_compiler.h"
#include "framework/node_registry.h"
#include "framework/resource_pool.h"
#include <cstddef>
#include <functional>
#include <memory>
#include <string>

namespace GryFlux
{

struct PipelineRunOptions
{
    size_t threadPoolSize = 0;
    size_t maxActivePackets = 0;
};

struct PipelineRunStats
{
    size_t packets = 0;
    long long durationMs = 0;
    double throughputPps = 0.0;
};

struct PipelineComponents
{
    // 运行组件由调用方选择，与图 JSON 保持分离。
    std::shared_ptr<DataSource> source;
    std::shared_ptr<ResourcePool> resourcePool;
    std::shared_ptr<DataConsumer> consumer;
    size_t packetCount = 0;
};

class PipelineRuntime
{
public:
    PipelineRuntime(const NodeRegistry &registry, const ContextRegistry &contextRegistry);

    CompiledGraph compileJson(const std::string &graphJson) const;

    // 运行已编译图，避免重复执行时再次解析配置文本。
    PipelineRunStats runCompiled(const CompiledGraph &compiled,
                                 PipelineComponents components,
                                 PipelineRunOptions options = {}) const;

    PipelineRunStats runJson(const std::string &graphJson,
                             const std::function<PipelineComponents(const CompiledGraph &)> &componentFactory,
                             PipelineRunOptions options = {}) const;

private:
    const NodeRegistry &registry_;
    const ContextRegistry &contextRegistry_;
};

} // 命名空间 GryFlux
