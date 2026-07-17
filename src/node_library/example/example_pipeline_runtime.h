#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 示例管线运行封装
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/graph_compiler.h"
#include "framework/context_registry.h"
#include "framework/node_registry.h"
#include <cstddef>
#include <string>

struct ExamplePipelineRunResult
{
    // 示例图运行后由接口服务以配置文本形式返回。
    size_t packets = 0;
    size_t consumed = 0;
    size_t failed = 0;
    long long durationMs = 0;
    double throughputPps = 0.0;
};

ExamplePipelineRunResult runExamplePipelineFromJson(const GryFlux::NodeRegistry &registry,
                                                    const GryFlux::ContextRegistry &contextRegistry,
                                                    const std::string &graphJson,
                                                    size_t packetCount = 60);

ExamplePipelineRunResult runExamplePipelineFromCompiled(const GryFlux::NodeRegistry &registry,
                                                        const GryFlux::ContextRegistry &contextRegistry,
                                                        const GryFlux::CompiledGraph &compiled,
                                                        size_t packetCount = 60);

std::string examplePipelineRunResultToJson(const ExamplePipelineRunResult &result);
