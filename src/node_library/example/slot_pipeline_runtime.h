#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 类型化 SlotPacket 管线运行封装
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/graph_compiler.h"
#include "framework/context_registry.h"
#include "framework/node_registry.h"
#include <cstddef>
#include <string>

struct SlotPipelineRunResult
{
    // 类型化图运行后由接口服务或 headless 命令行返回。
    size_t packets = 0;
    size_t consumed = 0;
    size_t failed = 0;
    GryFlux::SlotCounts slotCounts;
    long long durationMs = 0;
    double throughputPps = 0.0;
};

SlotPipelineRunResult runSlotPipelineFromCompiled(const GryFlux::NodeRegistry &registry,
                                                  const GryFlux::ContextRegistry &contextRegistry,
                                                  const GryFlux::CompiledGraph &compiled,
                                                  size_t packetCount = 64);

SlotPipelineRunResult runSlotPipelineFromJson(const GryFlux::NodeRegistry &registry,
                                              const GryFlux::ContextRegistry &contextRegistry,
                                              const std::string &graphJson,
                                              size_t packetCount = 64);

std::string slotPipelineRunResultToJson(const SlotPipelineRunResult &result);
