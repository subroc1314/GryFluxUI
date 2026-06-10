/*************************************************************************************************************************
 * GryFluxUI - 节点注册表
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/node_registry.h"
#include <algorithm>

namespace GryFlux
{

void NodeRegistry::registerNode(NodeDescriptor descriptor, Factory factory)
{
    // 严格注册，避免界面描述指向含糊或重复的构造工厂。
    if (descriptor.type.empty())
    {
        throw std::runtime_error("Cannot register a node with an empty type");
    }
    if (!factory)
    {
        throw std::runtime_error("Cannot register node '" + descriptor.type + "' with an empty factory");
    }
    if (entries_.find(descriptor.type) != entries_.end())
    {
        throw std::runtime_error("Node type '" + descriptor.type + "' is already registered");
    }

    const std::string type = descriptor.type;
    entries_.emplace(type, Entry{std::move(descriptor), std::move(factory)});
}

bool NodeRegistry::contains(const std::string &type) const
{
    return entries_.find(type) != entries_.end();
}

const NodeDescriptor &NodeRegistry::descriptor(const std::string &type) const
{
    auto it = entries_.find(type);
    if (it == entries_.end())
    {
        throw std::runtime_error("Node type '" + type + "' is not registered");
    }
    return it->second.descriptor;
}

std::shared_ptr<NodeBase> NodeRegistry::create(const std::string &type, const NodeBuildContext &context) const
{
    auto it = entries_.find(type);
    if (it == entries_.end())
    {
        throw std::runtime_error("Node type '" + type + "' is not registered");
    }
    return it->second.factory(context);
}

std::vector<NodeDescriptor> NodeRegistry::listDescriptors() const
{
    // 稳定排序让节点列表接口对浏览器节点面板保持确定性。
    std::vector<NodeDescriptor> descriptors;
    descriptors.reserve(entries_.size());
    for (const auto &entry : entries_)
    {
        descriptors.push_back(entry.second.descriptor);
    }
    std::sort(descriptors.begin(), descriptors.end(), [](const NodeDescriptor &a, const NodeDescriptor &b) {
        return a.type < b.type;
    });
    return descriptors;
}

} // 命名空间 GryFlux
