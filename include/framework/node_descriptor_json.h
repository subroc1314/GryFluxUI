#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 节点描述序列化
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 为浏览器侧节点面板序列化节点描述。
 *************************************************************************************************************************/

#include "framework/graph/node_descriptor.h"
#include <string>
#include <vector>

namespace GryFlux
{

std::string nodeDescriptorToJson(const NodeDescriptor &descriptor);
// 节点列表接口会直接返回这个数组。
std::string nodeDescriptorsToJson(const std::vector<NodeDescriptor> &descriptors);

} // 命名空间 GryFlux
