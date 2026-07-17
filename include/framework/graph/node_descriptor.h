#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 节点描述
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 描述节点端口和参数，使界面能生成合法图配置。
 *************************************************************************************************************************/

#include "framework/graph/node_params.h"
#include "framework/graph/port_type.h"
#include <string>
#include <vector>

namespace GryFlux
{

struct PortDesc
{
    std::string name;
    PortType type = PortType::Any;
    bool variadic = false;
};

struct NodeDescriptor
{
    // 描述只保存元数据，运行时构造函数由节点注册表管理。
    std::string type;
    std::string displayName;
    std::string category;
    // 空字符串表示节点不需要 Context；非空值是实现必须满足的逻辑契约。
    std::string contextContract;
    bool stateful = false;
    std::vector<PortDesc> inputs;
    std::vector<PortDesc> outputs;
    std::vector<ParamDesc> params;
};

} // 命名空间 GryFlux
