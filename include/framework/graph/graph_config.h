#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 图配置
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 界面控制面在编译前使用的图配置模型。
 *************************************************************************************************************************/

#include "framework/graph/node_params.h"
#include <cstddef>
#include <string>
#include <vector>

namespace GryFlux
{

enum class ConfigNodeRole
{
    Input,
    Task,
    Output
};

struct ConfigNode
{
    std::string id;
    std::string type;
    // 可选的 Context 实现类型；留空时由编译器解析该契约的默认实现。
    std::string contextType;
    ConfigNodeRole role = ConfigNodeRole::Task;
    NodeParams params;
};

struct ConfigEdge
{
    std::string fromNode;
    std::string fromPort;
    std::string toNode;
    std::string toPort;
};

struct GraphRuntimeConfig
{
    // 0 表示由运行时根据当前平台自动选择。
    size_t threadPoolSize = 0;
    size_t maxActivePackets = 0;
};

struct GraphConfig
{
    // 拓扑与少量全局调度参数统一保存，运行时布局仍由图编译器决定。
    std::vector<ConfigNode> nodes;
    std::vector<ConfigEdge> edges;
    GraphRuntimeConfig runtime;
};

} // 命名空间 GryFlux
