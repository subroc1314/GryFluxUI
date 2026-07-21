#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 图编译器
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 将界面图配置编译为不可变图模板和类型化槽位布局。
 *************************************************************************************************************************/

#include "framework/graph/graph_config.h"
#include "framework/graph_template.h"
#include "framework/context_registry.h"
#include "framework/node_registry.h"
#include "framework/slot_packet.h"
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <unordered_map>

namespace GryFlux
{

struct CompiledGraph
{
    // 运行时接收的是编译产物，不再依赖界面状态。
    std::shared_ptr<GraphTemplate> graphTemplate;
    SlotCounts slotCounts;
    std::vector<std::string> topologicalNodeIds;
    // 调度器使用资源键获取 Context。无参数冲突时资源键与 Context 类型相同。
    std::vector<std::string> requiredContextTypes;
    // 参数化 Context 可为同一实现类型创建多个独立资源池。
    std::unordered_map<std::string, NodeParams> contextParams;
    std::unordered_map<std::string, std::string> contextTypesByResourceKey;
    // 保存已校验的源配置，供数据源和输出等专用管线组件读取。
    GraphConfig config;
    GraphRuntimeConfig runtime;
};

class GraphCompileException : public std::runtime_error
{
public:
    // 携带节点和端口上下文，方便界面高亮精确错误位置。
    GraphCompileException(std::string code,
                          std::string message,
                          std::string nodeId = {},
                          std::string portName = {},
                          std::string edge = {});

    const std::string &code() const { return code_; }
    const std::string &nodeId() const { return nodeId_; }
    const std::string &portName() const { return portName_; }
    const std::string &edge() const { return edge_; }

private:
    std::string code_;
    std::string nodeId_;
    std::string portName_;
    std::string edge_;
};

class GraphCompiler
{
public:
    GraphCompiler(const NodeRegistry &registry, const ContextRegistry &contextRegistry);

    // 执行校验、拓扑排序、槽位分配和节点构造。
    CompiledGraph compile(const GraphConfig &config) const;

private:
    const NodeRegistry &registry_;
    const ContextRegistry &contextRegistry_;
};

} // 命名空间 GryFlux
