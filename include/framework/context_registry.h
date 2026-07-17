#pragma once

/*************************************************************************************************************************
 * GryFluxUI - Context 注册表
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 将节点声明的 Context 契约映射到可替换的具体实现及其资源工厂。
 *************************************************************************************************************************/

#include "framework/context.h"
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace GryFlux
{

class ResourcePool;

struct ContextDescriptor
{
    std::string type;
    std::string displayName;
    std::string contract;
    bool isDefault = false;
    std::chrono::milliseconds acquireTimeout{0};
};

class ContextRegistry
{
public:
    using Factory = std::function<std::vector<std::shared_ptr<Context>>()>;

    void registerContext(ContextDescriptor descriptor, Factory factory);
    bool contains(const std::string &type) const;
    const ContextDescriptor &descriptor(const std::string &type) const;
    std::string defaultForContract(const std::string &contract) const;
    std::vector<ContextDescriptor> listDescriptors() const;

    // 仅实例化编译图实际使用的实现，避免初始化无关硬件后端。
    std::shared_ptr<ResourcePool> createResourcePool(const std::vector<std::string> &requiredTypes) const;

private:
    struct Entry
    {
        ContextDescriptor descriptor;
        Factory factory;
    };

    std::unordered_map<std::string, Entry> entries_;
    std::unordered_map<std::string, std::string> defaults_;
};

std::string contextDescriptorsToJson(const std::vector<ContextDescriptor> &descriptors);

} // 命名空间 GryFlux
