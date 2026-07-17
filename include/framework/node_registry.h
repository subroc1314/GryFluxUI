#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 节点注册表
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 保存界面和图编译器使用的节点描述与构造工厂。
 *************************************************************************************************************************/

#include "framework/graph/node_descriptor.h"
#include "framework/node_base.h"
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace GryFlux
{

struct SlotRef
{
    PortType type = PortType::Any;
    size_t index = 0;
};

class NodeBuildContext
{
public:
    explicit NodeBuildContext(NodeParams params = {}, std::string contextType = {})
        : params_(std::move(params)), contextType_(std::move(contextType))
    {
    }

    const NodeParams &params() const
    {
        return params_;
    }

    const std::string &contextType() const
    {
        return contextType_;
    }

    // 编译器在调用节点工厂前写入已解析的槽位索引。
    void setInputSlot(const std::string &portName, SlotRef slot)
    {
        inputSlots_[portName].push_back(slot);
    }

    void setOutputSlot(const std::string &portName, SlotRef slot)
    {
        outputSlots_[portName] = slot;
    }

    const SlotRef &input(const std::string &portName) const
    {
        const auto &slots = inputs(portName);
        if (slots.empty())
        {
            throw std::runtime_error("Input port '" + portName + "' has no connected slot");
        }
        return slots.front();
    }

    const std::vector<SlotRef> &inputs(const std::string &portName) const
    {
        auto it = inputSlots_.find(portName);
        if (it == inputSlots_.end())
        {
            throw std::runtime_error("Input port '" + portName + "' not found in build context");
        }
        return it->second;
    }

    const SlotRef &output(const std::string &portName) const
    {
        auto it = outputSlots_.find(portName);
        if (it == outputSlots_.end())
        {
            throw std::runtime_error("Output port '" + portName + "' not found in build context");
        }
        return it->second;
    }

private:
    NodeParams params_;
    std::string contextType_;
    std::unordered_map<std::string, std::vector<SlotRef>> inputSlots_;
    std::unordered_map<std::string, SlotRef> outputSlots_;
};

class NodeRegistry
{
public:
    using Factory = std::function<std::shared_ptr<NodeBase>(const NodeBuildContext &)>;

    // 注册过程把界面元数据和运行时节点构造函数绑定起来。
    void registerNode(NodeDescriptor descriptor, Factory factory);
    bool contains(const std::string &type) const;
    const NodeDescriptor &descriptor(const std::string &type) const;
    std::shared_ptr<NodeBase> create(const std::string &type, const NodeBuildContext &context) const;
    std::vector<NodeDescriptor> listDescriptors() const;

private:
    struct Entry
    {
        NodeDescriptor descriptor;
        Factory factory;
    };

    std::unordered_map<std::string, Entry> entries_;
};

} // 命名空间 GryFlux
