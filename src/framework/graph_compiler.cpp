/*************************************************************************************************************************
 * GryFluxUI - 图编译器
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/graph_compiler.h"
#include "framework/template_builder.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>

namespace GryFlux
{
GraphCompileException::GraphCompileException(std::string code,
                                             std::string message,
                                             std::string nodeId,
                                             std::string portName,
                                             std::string edge)
    : std::runtime_error(std::move(message)),
      code_(std::move(code)),
      nodeId_(std::move(nodeId)),
      portName_(std::move(portName)),
      edge_(std::move(edge))
{
}

namespace
{

GraphCompileException compileError(const std::string &code,
                                   const std::string &message,
                                   const std::string &nodeId = {},
                                   const std::string &portName = {},
                                   const std::string &edge = {})
{
    return GraphCompileException(code, message, nodeId, portName, edge);
}

using NodeMap = std::unordered_map<std::string, const ConfigNode *>;
using EdgeListMap = std::unordered_map<std::string, std::vector<const ConfigEdge *>>;
using SlotMap = std::unordered_map<std::string, SlotRef>;
using BuildContextMap = std::unordered_map<std::string, NodeBuildContext>;
using ResolvedContextMap = std::unordered_map<std::string, std::string>;

std::string portKey(const std::string &nodeId, const std::string &portName)
{
    return nodeId + "." + portName;
}

const PortDesc *findPort(const std::vector<PortDesc> &ports, const std::string &name)
{
    auto it = std::find_if(ports.begin(), ports.end(), [&name](const PortDesc &port) {
        return port.name == name;
    });
    return it == ports.end() ? nullptr : &(*it);
}

const ParamDesc *findParam(const std::vector<ParamDesc> &params, const std::string &name)
{
    auto it = std::find_if(params.begin(), params.end(), [&name](const ParamDesc &param) {
        return param.name == name;
    });
    return it == params.end() ? nullptr : &(*it);
}

const char *paramTypeName(ParamType type)
{
    switch (type)
    {
    case ParamType::Bool:
        return "bool";
    case ParamType::Int:
        return "int";
    case ParamType::Float:
        return "float";
    case ParamType::String:
        return "string";
    case ParamType::FloatList:
        return "float_list";
    case ParamType::StringList:
        return "string_list";
    }
    return "unknown";
}

NodeParamValue normalizeParamValue(const std::string &nodeId,
                                   const ParamDesc &desc,
                                   const NodeParamValue &value)
{
    // 只接受描述中声明的类型，同时允许界面数字输入从整数提升到浮点数。
    switch (desc.type)
    {
    case ParamType::Bool:
        if (std::holds_alternative<bool>(value))
        {
            return value;
        }
        break;
    case ParamType::Int:
        if (std::holds_alternative<int64_t>(value))
        {
            return value;
        }
        break;
    case ParamType::Float:
        if (std::holds_alternative<double>(value))
        {
            return value;
        }
        if (std::holds_alternative<int64_t>(value))
        {
            return static_cast<double>(std::get<int64_t>(value));
        }
        break;
    case ParamType::String:
        if (std::holds_alternative<std::string>(value))
        {
            return value;
        }
        break;
    case ParamType::FloatList:
        if (std::holds_alternative<std::vector<double>>(value))
        {
            return value;
        }
        break;
    case ParamType::StringList:
        if (std::holds_alternative<std::vector<std::string>>(value))
        {
            return value;
        }
        break;
    }

    throw compileError("param.type_mismatch",
                       "Parameter '" + nodeId + "." + desc.name + "' must be " + paramTypeName(desc.type),
                       nodeId,
                       desc.name);
}

double numericParamValue(const NodeParamValue &value)
{
    if (std::holds_alternative<int64_t>(value))
    {
        return static_cast<double>(std::get<int64_t>(value));
    }
    if (std::holds_alternative<double>(value))
    {
        return std::get<double>(value);
    }
    return 0.0;
}

void validateParamRange(const std::string &nodeId, const ParamDesc &desc, const NodeParamValue &value)
{
    if (!desc.hasRange)
    {
        return;
    }
    if (desc.type != ParamType::Int && desc.type != ParamType::Float)
    {
        return;
    }

    const double numeric = numericParamValue(value);
    if (numeric < desc.minValue || numeric > desc.maxValue)
    {
        throw compileError("param.out_of_range",
                           "Parameter '" + nodeId + "." + desc.name + "' is outside allowed range [" +
                               std::to_string(desc.minValue) + ", " + std::to_string(desc.maxValue) + "]",
                           nodeId,
                           desc.name);
    }
}

NodeParams effectiveNodeParams(const ConfigNode &node, const NodeDescriptor &desc)
{
    NodeParams effective;

    // 未知参数在节点构造前拒绝，保证 UI 错误定位精确。
    for (const auto &entry : node.params.values())
    {
        if (!findParam(desc.params, entry.first))
        {
            throw compileError("param.unknown",
                               "Node '" + node.id + "' has unknown parameter '" + entry.first + "'",
                               node.id,
                               entry.first);
        }
    }

    for (const auto &param : desc.params)
    {
        if (param.name.empty())
        {
            continue;
        }

        NodeParamValue value;
        if (node.params.contains(param.name))
        {
            value = normalizeParamValue(node.id, param, node.params.at(param.name));
        }
        else if (param.hasDefault)
        {
            value = normalizeParamValue(node.id, param, param.defaultValue);
        }
        else
        {
            throw compileError("param.missing",
                               "Node '" + node.id + "' is missing required parameter '" + param.name + "'",
                               node.id,
                               param.name);
        }

        validateParamRange(node.id, param, value);
        effective.set(param.name, std::move(value));
    }

    return effective;
}

std::string resolveNodeContext(const ConfigNode &node,
                               const NodeDescriptor &desc,
                               const ContextRegistry &contextRegistry)
{
    if (desc.contextContract.empty())
    {
        if (!node.contextType.empty())
        {
            throw compileError("context.unexpected",
                               "Node '" + node.id + "' does not accept a Context implementation",
                               node.id);
        }
        return {};
    }

    if (node.role != ConfigNodeRole::Task)
    {
        throw compileError("context.invalid_role",
                           "Node '" + node.id + "' requires a Context and must use the task role",
                           node.id);
    }

    std::string selected = node.contextType;
    if (selected.empty())
    {
        selected = contextRegistry.defaultForContract(desc.contextContract);
        if (selected.empty())
        {
            throw compileError("context.missing_default",
                               "No default Context is registered for contract '" + desc.contextContract +
                                   "' required by node '" + node.id + "'",
                               node.id);
        }
    }

    if (!contextRegistry.contains(selected))
    {
        throw compileError("context.unavailable",
                           "Context implementation '" + selected + "' selected by node '" + node.id +
                               "' is not registered",
                           node.id);
    }

    const auto &context = contextRegistry.descriptor(selected);
    if (context.contract != desc.contextContract)
    {
        throw compileError("context.incompatible",
                           "Context implementation '" + selected + "' provides contract '" + context.contract +
                               "', but node '" + node.id + "' requires '" + desc.contextContract + "'",
                           node.id);
    }
    return selected;
}

SlotRef allocateSlot(PortType type, SlotCounts &counts)
{
    // 类型化端口在编译阶段一次性预留 packet 存储。
    SlotRef slot;
    slot.type = type;

    switch (type)
    {
    case PortType::Image:
        slot.index = counts.images++;
        break;
    case PortType::Tensor:
        slot.index = counts.tensors++;
        break;
    case PortType::Detections:
        slot.index = counts.detections++;
        break;
    case PortType::Tracks:
        slot.index = counts.tracks++;
        break;
    case PortType::Metadata:
        slot.index = counts.metadata++;
        break;
    case PortType::Scalar:
        slot.index = counts.scalars++;
        break;
    case PortType::Any:
        throw compileError("slot.any", "Cannot allocate a packet slot for PortType::Any");
    }

    return slot;
}

NodeMap buildNodeMap(const GraphConfig &config)
{
    NodeMap nodes;
    for (const auto &node : config.nodes)
    {
        if (node.id.empty())
        {
            throw compileError("node.empty_id", "Graph contains a node with an empty id");
        }
        if (!nodes.emplace(node.id, &node).second)
        {
            throw compileError("node.duplicate_id", "Duplicate node id '" + node.id + "'", node.id);
        }
    }
    return nodes;
}

void validateRoles(const GraphConfig &config)
{
    size_t inputCount = 0;
    size_t outputCount = 0;
    for (const auto &node : config.nodes)
    {
        if (node.role == ConfigNodeRole::Input)
        {
            inputCount++;
        }
        else if (node.role == ConfigNodeRole::Output)
        {
            outputCount++;
        }
    }

    if (inputCount != 1)
    {
        throw compileError("graph.input_count", "GraphTemplate currently requires exactly one input node");
    }
    if (outputCount != 1)
    {
        throw compileError("graph.output_count", "GraphTemplate currently requires exactly one output node");
    }
}

void validateNodeTypes(const GraphConfig &config, const NodeRegistry &registry)
{
    for (const auto &node : config.nodes)
    {
        if (!registry.contains(node.type))
        {
            throw compileError("node.unregistered_type",
                               "Node '" + node.id + "' uses unregistered type '" + node.type + "'",
                               node.id);
        }
    }
}

void buildEdgeMaps(const GraphConfig &config,
                   const NodeMap &nodes,
                   const NodeRegistry &registry,
                   EdgeListMap &incoming,
                   EdgeListMap &outgoing)
{
    std::set<std::string> seenEdges;

    for (const auto &edge : config.edges)
    {
        auto fromIt = nodes.find(edge.fromNode);
        auto toIt = nodes.find(edge.toNode);
        if (fromIt == nodes.end())
        {
            throw compileError("edge.unknown_source",
                               "Edge references unknown source node '" + edge.fromNode + "'",
                               edge.fromNode,
                               {},
                               edge.fromNode + "->" + edge.toNode);
        }
        if (toIt == nodes.end())
        {
            throw compileError("edge.unknown_target",
                               "Edge references unknown target node '" + edge.toNode + "'",
                               edge.toNode,
                               {},
                               edge.fromNode + "->" + edge.toNode);
        }

        const auto &fromDesc = registry.descriptor(fromIt->second->type);
        const auto &toDesc = registry.descriptor(toIt->second->type);
        const PortDesc *fromPort = findPort(fromDesc.outputs, edge.fromPort);
        const PortDesc *toPort = findPort(toDesc.inputs, edge.toPort);

        if (!fromPort)
        {
            throw compileError("port.missing_output",
                               "Node '" + edge.fromNode + "' has no output port '" + edge.fromPort + "'",
                               edge.fromNode,
                               edge.fromPort,
                               edge.fromNode + "." + edge.fromPort + "->" + edge.toNode + "." + edge.toPort);
        }
        if (!toPort)
        {
            throw compileError("port.missing_input",
                               "Node '" + edge.toNode + "' has no input port '" + edge.toPort + "'",
                               edge.toNode,
                               edge.toPort,
                               edge.fromNode + "." + edge.fromPort + "->" + edge.toNode + "." + edge.toPort);
        }
        if (!isPortTypeCompatible(fromPort->type, toPort->type))
        {
            throw compileError("port.type_mismatch",
                               "Cannot connect " + edge.fromNode + "." + edge.fromPort + " (" +
                                   toString(fromPort->type) + ") to " + edge.toNode + "." + edge.toPort +
                                   " (" + toString(toPort->type) + ")",
                               edge.toNode,
                               edge.toPort,
                               edge.fromNode + "." + edge.fromPort + "->" + edge.toNode + "." + edge.toPort);
        }

        const std::string edgeKey = edge.fromNode + "." + edge.fromPort + "->" + edge.toNode + "." + edge.toPort;
        if (!seenEdges.insert(edgeKey).second)
        {
            throw compileError("edge.duplicate", "Duplicate edge '" + edgeKey + "'", {}, {}, edgeKey);
        }

        incoming[edge.toNode].push_back(&edge);
        outgoing[edge.fromNode].push_back(&edge);
    }
}

void validatePorts(const GraphConfig &config,
                   const NodeRegistry &registry,
                   const EdgeListMap &incoming,
                   const EdgeListMap &outgoing)
{
    for (const auto &node : config.nodes)
    {
        const auto &desc = registry.descriptor(node.type);

        if (node.role == ConfigNodeRole::Input && incoming.find(node.id) != incoming.end())
        {
            throw compileError("node.input_has_incoming",
                               "Input node '" + node.id + "' cannot have incoming edges",
                               node.id);
        }
        if (node.role == ConfigNodeRole::Output && outgoing.find(node.id) != outgoing.end())
        {
            throw compileError("node.output_has_outgoing",
                               "Output node '" + node.id + "' cannot have outgoing edges",
                               node.id);
        }

        for (const auto &input : desc.inputs)
        {
            size_t count = 0;
            auto it = incoming.find(node.id);
            if (it != incoming.end())
            {
                for (const auto *edge : it->second)
                {
                    if (edge->toPort == input.name)
                    {
                        count++;
                    }
                }
            }

            if (count == 0)
            {
                throw compileError("port.unconnected_input",
                                   "Input port '" + node.id + "." + input.name + "' is not connected",
                                   node.id,
                                   input.name);
            }
            if (!input.variadic && count > 1)
            {
                throw compileError("port.multiple_edges",
                                   "Input port '" + node.id + "." + input.name + "' does not accept multiple edges",
                                   node.id,
                                   input.name);
            }
        }
    }
}

std::vector<std::string> topologicalSort(const GraphConfig &config,
                                         const EdgeListMap &incoming,
                                         const EdgeListMap &outgoing)
{
    // 卡恩拓扑排序在构建图模板前发现环。
    std::unordered_map<std::string, size_t> indegree;
    for (const auto &node : config.nodes)
    {
        auto it = incoming.find(node.id);
        indegree[node.id] = it == incoming.end() ? 0 : it->second.size();
    }

    std::queue<std::string> ready;
    for (const auto &node : config.nodes)
    {
        if (indegree[node.id] == 0)
        {
            ready.push(node.id);
        }
    }

    std::vector<std::string> order;
    order.reserve(config.nodes.size());
    while (!ready.empty())
    {
        const auto id = ready.front();
        ready.pop();
        order.push_back(id);

        auto outIt = outgoing.find(id);
        if (outIt == outgoing.end())
        {
            continue;
        }
        for (const auto *edge : outIt->second)
        {
            auto it = indegree.find(edge->toNode);
            if (it == indegree.end())
            {
                continue;
            }
            if (--it->second == 0)
            {
                ready.push(edge->toNode);
            }
        }
    }

    if (order.size() != config.nodes.size())
    {
        throw compileError("graph.cycle", "Graph contains a cycle");
    }
    return order;
}

std::vector<std::string> graphTemplateOrder(const std::vector<std::string> &topoOrder, const NodeMap &nodes)
{
    std::vector<std::string> ordered;
    ordered.reserve(topoOrder.size());

    for (const auto &id : topoOrder)
    {
        if (nodes.at(id)->role == ConfigNodeRole::Input)
        {
            ordered.push_back(id);
            break;
        }
    }

    for (const auto &id : topoOrder)
    {
        if (nodes.at(id)->role == ConfigNodeRole::Task)
        {
            ordered.push_back(id);
        }
    }

    for (const auto &id : topoOrder)
    {
        if (nodes.at(id)->role == ConfigNodeRole::Output)
        {
            ordered.push_back(id);
            break;
        }
    }

    return ordered;
}

std::vector<std::string> predecessorIds(const std::string &nodeId, const EdgeListMap &incoming)
{
    std::vector<std::string> predecessors;
    auto it = incoming.find(nodeId);
    if (it == incoming.end())
    {
        return predecessors;
    }

    for (const auto *edge : it->second)
    {
        predecessors.push_back(edge->fromNode);
    }
    std::sort(predecessors.begin(), predecessors.end());
    predecessors.erase(std::unique(predecessors.begin(), predecessors.end()), predecessors.end());
    return predecessors;
}

} // 匿名命名空间

GraphCompiler::GraphCompiler(const NodeRegistry &registry, const ContextRegistry &contextRegistry)
    : registry_(registry), contextRegistry_(contextRegistry)
{
}

CompiledGraph GraphCompiler::compile(const GraphConfig &config) const
{
    if (config.nodes.empty())
    {
        throw compileError("graph.empty", "Cannot compile an empty graph");
    }

    validateRoles(config);
    validateNodeTypes(config, registry_);

    const NodeMap nodes = buildNodeMap(config);
    EdgeListMap incoming;
    EdgeListMap outgoing;
    buildEdgeMaps(config, nodes, registry_, incoming, outgoing);
    validatePorts(config, registry_, incoming, outgoing);

    const auto topoOrder = topologicalSort(config, incoming, outgoing);
    const auto orderedForTemplate = graphTemplateOrder(topoOrder, nodes);

    // 构建上下文把已解析的槽位索引传给节点工厂。
    SlotCounts slotCounts;
    SlotMap outputSlots;
    BuildContextMap buildContexts;
    ResolvedContextMap resolvedContextResources;
    std::vector<std::string> requiredContextTypes;
    std::unordered_map<std::string, NodeParams> contextParams;
    std::unordered_map<std::string, std::string> contextTypesByResourceKey;

    for (const auto &node : config.nodes)
    {
        const auto &desc = registry_.descriptor(node.type);
        const auto effectiveParams = effectiveNodeParams(node, desc);
        const auto contextType = resolveNodeContext(node, desc, contextRegistry_);
        buildContexts.emplace(node.id, NodeBuildContext(effectiveParams, contextType));
        std::string resourceKey;
        if (!contextType.empty())
        {
            auto existing = std::find_if(requiredContextTypes.begin(), requiredContextTypes.end(),
                                         [&](const std::string &key) {
                                             return contextTypesByResourceKey.at(key) == contextType &&
                                                    contextParams.at(key) == effectiveParams;
                                         });
            if (existing != requiredContextTypes.end())
            {
                resourceKey = *existing;
            }
            else
            {
                resourceKey = contextTypesByResourceKey.find(contextType) == contextTypesByResourceKey.end()
                                  ? contextType
                                  : contextType + "@" + node.id;
                while (contextTypesByResourceKey.find(resourceKey) != contextTypesByResourceKey.end())
                {
                    resourceKey.push_back('@');
                }
                requiredContextTypes.push_back(resourceKey);
                contextParams.emplace(resourceKey, effectiveParams);
                contextTypesByResourceKey.emplace(resourceKey, contextType);
            }
        }
        resolvedContextResources.emplace(node.id, std::move(resourceKey));
        for (const auto &output : desc.outputs)
        {
            if (output.type == PortType::Any)
            {
                continue;
            }
            SlotRef slot = allocateSlot(output.type, slotCounts);
            outputSlots[portKey(node.id, output.name)] = slot;
            buildContexts.at(node.id).setOutputSlot(output.name, slot);
        }
    }

    for (const auto &edge : config.edges)
    {
        const auto key = portKey(edge.fromNode, edge.fromPort);
        auto slotIt = outputSlots.find(key);
        if (slotIt == outputSlots.end())
        {
            const auto &fromDesc = registry_.descriptor(nodes.at(edge.fromNode)->type);
            const auto &toDesc = registry_.descriptor(nodes.at(edge.toNode)->type);
            const PortDesc *fromPort = findPort(fromDesc.outputs, edge.fromPort);
            const PortDesc *toPort = findPort(toDesc.inputs, edge.toPort);
            if (fromPort && toPort && fromPort->type == PortType::Any && toPort->type == PortType::Any)
            {
                continue;
            }
            throw compileError("slot.missing",
                               "No slot allocated for output port '" + key + "'",
                               edge.fromNode,
                               edge.fromPort,
                               key);
        }
        buildContexts.at(edge.toNode).setInputSlot(edge.toPort, slotIt->second);
    }

    // 从这里开始运行图不可变，且不再依赖界面状态。
    auto graphTemplate = GraphTemplate::buildOnce([&](TemplateBuilder *builder) {
        for (const auto &nodeId : orderedForTemplate)
        {
            const auto &node = *nodes.at(nodeId);
            std::shared_ptr<NodeBase> nodeImpl;
            try
            {
                nodeImpl = registry_.create(node.type, buildContexts.at(node.id));
            }
            catch (const GraphCompileException &)
            {
                throw;
            }
            catch (const std::exception &e)
            {
                throw compileError("node.create_failed",
                                   "Failed to create node '" + node.id + "': " + e.what(),
                                   node.id);
            }

            if (node.role == ConfigNodeRole::Input)
            {
                builder->setInputNode(node.id, std::move(nodeImpl));
            }
            else if (node.role == ConfigNodeRole::Output)
            {
                builder->setOutputNode(node.id, std::move(nodeImpl), predecessorIds(node.id, incoming));
            }
            else
            {
                builder->addTask(node.id,
                                 std::move(nodeImpl),
                                 resolvedContextResources.at(node.id),
                                 predecessorIds(node.id, incoming));
            }
        }
    });

    CompiledGraph compiled;
    compiled.graphTemplate = std::move(graphTemplate);
    compiled.slotCounts = slotCounts;
    compiled.topologicalNodeIds = topoOrder;
    compiled.requiredContextTypes = std::move(requiredContextTypes);
    compiled.contextParams = std::move(contextParams);
    compiled.contextTypesByResourceKey = std::move(contextTypesByResourceKey);
    compiled.config = config;
    compiled.runtime = config.runtime;
    return compiled;
}

} // 命名空间 GryFlux
