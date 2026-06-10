#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 图像管线运行封装
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/graph_compiler.h"
#include "framework/node_registry.h"
#include <cstddef>
#include <string>

struct ImagePipelineRunResult
{
    // 图像图运行后由接口服务以配置文本形式返回。
    size_t packets = 0;
    size_t consumed = 0;
    size_t failed = 0;
    size_t imageSlots = 0;
    long long durationMs = 0;
    double throughputPps = 0.0;
};

ImagePipelineRunResult runImagePipelineFromCompiled(const GryFlux::NodeRegistry &registry,
                                                    const GryFlux::CompiledGraph &compiled,
                                                    size_t packetCount = 64);

ImagePipelineRunResult runImagePipelineFromJson(const GryFlux::NodeRegistry &registry,
                                                const std::string &graphJson,
                                                size_t packetCount = 64);

std::string imagePipelineRunResultToJson(const ImagePipelineRunResult &result);
