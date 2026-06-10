#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 端口类型
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 界面连线检查和类型化数据包槽位分配使用的端口类型集合。
 *************************************************************************************************************************/

#include <string>

namespace GryFlux
{

enum class PortType
{
    Any,
    Image,
    Tensor,
    Detections,
    Tracks,
    Metadata,
    Scalar
};

inline const char *toString(PortType type)
{
    switch (type)
    {
    case PortType::Any:
        return "Any";
    case PortType::Image:
        return "Image";
    case PortType::Tensor:
        return "Tensor";
    case PortType::Detections:
        return "Detections";
    case PortType::Tracks:
        return "Tracks";
    case PortType::Metadata:
        return "Metadata";
    case PortType::Scalar:
        return "Scalar";
    }
    return "Unknown";
}

inline bool isPortTypeCompatible(PortType from, PortType to)
{
    // 任意类型保持旧节点和示例节点可连接，类型端口负责保护数据包布局。
    return from == PortType::Any || to == PortType::Any || from == to;
}

} // 命名空间 GryFlux
