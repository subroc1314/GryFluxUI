/*************************************************************************************************************************
 * GryFluxUI - Context 注册表
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/context_registry.h"
#include "framework/resource_pool.h"
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace GryFlux
{
namespace
{

std::string escapeJson(const std::string &value)
{
    std::ostringstream out;
    for (const unsigned char ch : value)
    {
        switch (ch)
        {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (ch < 0x20)
            {
                const char hex[] = "0123456789abcdef";
                out << "\\u00" << hex[(ch >> 4) & 0xf] << hex[ch & 0xf];
            }
            else
            {
                out << static_cast<char>(ch);
            }
        }
    }
    return out.str();
}

} // 匿名命名空间

void ContextRegistry::registerContext(ContextDescriptor descriptor, Factory factory)
{
    if (descriptor.type.empty())
    {
        throw std::runtime_error("Cannot register a Context with an empty type");
    }
    if (descriptor.contract.empty())
    {
        throw std::runtime_error("Context '" + descriptor.type + "' must declare a contract");
    }
    if (!factory)
    {
        throw std::runtime_error("Cannot register Context '" + descriptor.type + "' with an empty factory");
    }
    if (descriptor.acquireTimeout.count() < 0)
    {
        throw std::runtime_error("Context '" + descriptor.type + "' cannot use a negative acquire timeout");
    }
    if (entries_.find(descriptor.type) != entries_.end())
    {
        throw std::runtime_error("Context type '" + descriptor.type + "' is already registered");
    }
    if (descriptor.isDefault && defaults_.find(descriptor.contract) != defaults_.end())
    {
        throw std::runtime_error("Context contract '" + descriptor.contract + "' already has a default implementation");
    }

    const std::string type = descriptor.type;
    const std::string contract = descriptor.contract;
    const bool isDefault = descriptor.isDefault;
    entries_.emplace(type, Entry{std::move(descriptor), std::move(factory)});
    if (isDefault)
    {
        defaults_.emplace(contract, type);
    }
}

void ContextRegistry::registerContext(ContextDescriptor descriptor, LegacyFactory factory)
{
    if (!factory)
    {
        throw std::runtime_error("Cannot register Context with an empty legacy factory");
    }
    registerContext(std::move(descriptor), [factory = std::move(factory)](const NodeParams &) {
        return factory();
    });
}

bool ContextRegistry::contains(const std::string &type) const
{
    return entries_.find(type) != entries_.end();
}

const ContextDescriptor &ContextRegistry::descriptor(const std::string &type) const
{
    const auto it = entries_.find(type);
    if (it == entries_.end())
    {
        throw std::runtime_error("Context type '" + type + "' is not registered");
    }
    return it->second.descriptor;
}

std::string ContextRegistry::defaultForContract(const std::string &contract) const
{
    const auto it = defaults_.find(contract);
    return it == defaults_.end() ? std::string{} : it->second;
}

std::vector<ContextDescriptor> ContextRegistry::listDescriptors() const
{
    std::vector<ContextDescriptor> descriptors;
    descriptors.reserve(entries_.size());
    for (const auto &entry : entries_)
    {
        descriptors.push_back(entry.second.descriptor);
    }
    std::sort(descriptors.begin(), descriptors.end(), [](const ContextDescriptor &a, const ContextDescriptor &b) {
        if (a.contract != b.contract)
        {
            return a.contract < b.contract;
        }
        if (a.isDefault != b.isDefault)
        {
            return a.isDefault;
        }
        return a.type < b.type;
    });
    return descriptors;
}

std::shared_ptr<ResourcePool> ContextRegistry::createResourcePool(
    const std::vector<std::string> &requiredResourceKeys,
    const std::unordered_map<std::string, NodeParams> &contextParams,
    const std::unordered_map<std::string, std::string> &contextTypesByResourceKey) const
{
    auto pool = std::make_shared<ResourcePool>();
    std::unordered_set<std::string> created;

    for (const auto &resourceKey : requiredResourceKeys)
    {
        if (!created.emplace(resourceKey).second)
        {
            continue;
        }
        const auto typeIt = contextTypesByResourceKey.find(resourceKey);
        std::string type = typeIt == contextTypesByResourceKey.end() ? resourceKey : typeIt->second;
        auto it = entries_.find(type);
        if (it == entries_.end() && typeIt == contextTypesByResourceKey.end())
        {
            // 兼容旧运行封装：未传资源键映射时，从编译器生成的 "type@node" 键恢复实现类型。
            size_t bestMatchLength = 0;
            for (auto candidate = entries_.begin(); candidate != entries_.end(); ++candidate)
            {
                const std::string prefix = candidate->first + "@";
                if (resourceKey.rfind(prefix, 0) == 0 && candidate->first.size() > bestMatchLength)
                {
                    bestMatchLength = candidate->first.size();
                    type = candidate->first;
                    it = candidate;
                }
            }
        }
        if (it == entries_.end())
        {
            throw std::runtime_error("Cannot create unregistered Context type '" + type + "'");
        }
        const auto paramsIt = contextParams.find(resourceKey);
        const NodeParams params = paramsIt == contextParams.end() ? NodeParams{} : paramsIt->second;
        auto instances = it->second.factory(params);
        if (instances.empty())
        {
            throw std::runtime_error("Context factory '" + type + "' returned no instances");
        }
        if (std::any_of(instances.begin(), instances.end(), [](const std::shared_ptr<Context> &instance) {
                return !instance;
            }))
        {
            throw std::runtime_error("Context factory '" + type + "' returned a null instance");
        }
        pool->registerResourceType(resourceKey, std::move(instances), it->second.descriptor.acquireTimeout);
    }
    return pool;
}

std::string contextDescriptorsToJson(const std::vector<ContextDescriptor> &descriptors)
{
    std::ostringstream out;
    out << "{\"contexts\": [";
    for (size_t i = 0; i < descriptors.size(); ++i)
    {
        if (i > 0)
        {
            out << ", ";
        }
        const auto &descriptor = descriptors[i];
        out << "{";
        out << "\"type\": \"" << escapeJson(descriptor.type) << "\", ";
        out << "\"display_name\": \"" << escapeJson(descriptor.displayName) << "\", ";
        out << "\"contract\": \"" << escapeJson(descriptor.contract) << "\", ";
        out << "\"default\": " << (descriptor.isDefault ? "true" : "false") << ", ";
        out << "\"acquire_timeout_ms\": " << descriptor.acquireTimeout.count();
        out << "}";
    }
    out << "]}";
    return out.str();
}

} // 命名空间 GryFlux
