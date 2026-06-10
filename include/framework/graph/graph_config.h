#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 图配置
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 界面控制面在编译前使用的图配置模型。
 *************************************************************************************************************************/

#include "framework/graph/node_params.h"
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

struct GraphConfig
{
    // 界面和保存配置只描述拓扑，运行时布局由图编译器决定。
    std::vector<ConfigNode> nodes;
    std::vector<ConfigEdge> edges;
};

} // 命名空间 GryFlux
