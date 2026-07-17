#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 图像示例节点
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/node_registry.h"

// 注册 image_graph.json 使用的内置 cv::Mat 图像示例节点。
void registerImageExampleNodes(GryFlux::NodeRegistry &registry);
