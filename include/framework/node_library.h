#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 节点库开发辅助接口
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 将节点描述、构造参数绑定和 Context 实例创建中的重复代码收敛为编译期辅助工具。
 *************************************************************************************************************************/

#include "framework/context_registry.h"
#include "framework/node_registry.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace GryFlux
{
namespace NodeLibrary
{

class Descriptor
{
public:
    Descriptor(std::string type, std::string displayName, std::string category)
    {
        value_.type = std::move(type);
        value_.displayName = std::move(displayName);
        value_.category = std::move(category);
    }

    Descriptor &input(std::string name, PortType type, bool variadic = false)
    {
        value_.inputs.push_back({std::move(name), type, variadic});
        return *this;
    }

    Descriptor &output(std::string name, PortType type)
    {
        value_.outputs.push_back({std::move(name), type, false});
        return *this;
    }

    Descriptor &parameter(ParamDesc parameter)
    {
        value_.params.push_back(std::move(parameter));
        return *this;
    }

    Descriptor &boolParam(std::string name, bool defaultValue)
    {
        return parameter(makeBoolParam(name, defaultValue));
    }

    Descriptor &intParam(std::string name,
                         int64_t defaultValue,
                         double minValue,
                         double maxValue)
    {
        return parameter(makeIntParam(name, defaultValue, minValue, maxValue));
    }

    Descriptor &floatParam(std::string name,
                           double defaultValue,
                           double minValue,
                           double maxValue)
    {
        return parameter(makeFloatParam(name, defaultValue, minValue, maxValue));
    }

    Descriptor &stringParam(std::string name, std::string defaultValue)
    {
        return parameter(makeStringParam(name, defaultValue));
    }

    Descriptor &context(std::string contract)
    {
        value_.contextContract = std::move(contract);
        return *this;
    }

    Descriptor &stateful(bool enabled = true)
    {
        value_.stateful = enabled;
        return *this;
    }

    NodeDescriptor build() &&
    {
        return std::move(value_);
    }

private:
    NodeDescriptor value_;
};

template<typename T>
T paramValue(const NodeParams &params, const std::string &name, T fallback)
{
    if constexpr (std::is_same_v<T, bool>)
    {
        return params.getOr<bool>(name, fallback);
    }
    else if constexpr (std::is_integral_v<T>)
    {
        return static_cast<T>(params.getOr<int64_t>(name, static_cast<int64_t>(fallback)));
    }
    else if constexpr (std::is_floating_point_v<T>)
    {
        return static_cast<T>(params.getOr<double>(name, static_cast<double>(fallback)));
    }
    else
    {
        return params.getOr<T>(name, fallback);
    }
}

struct InputSlotBinding
{
    std::string name;

    std::size_t operator()(const NodeBuildContext &context) const
    {
        return context.input(name).index;
    }
};

struct InputSlotsBinding
{
    std::string name;

    std::vector<std::size_t> operator()(const NodeBuildContext &context) const
    {
        std::vector<std::size_t> result;
        const auto &slots = context.inputs(name);
        result.reserve(slots.size());
        for (const auto &slot : slots)
        {
            result.push_back(slot.index);
        }
        return result;
    }
};

struct OutputSlotBinding
{
    std::string name;

    std::size_t operator()(const NodeBuildContext &context) const
    {
        return context.output(name).index;
    }
};

struct ContextTypeBinding
{
    std::string operator()(const NodeBuildContext &context) const
    {
        return context.contextType();
    }
};

template<typename T>
struct ParamBinding
{
    std::string name;
    T fallback;

    T operator()(const NodeBuildContext &context) const
    {
        return paramValue<T>(context.params(), name, fallback);
    }
};

template<typename T>
struct ValueBinding
{
    T value;

    T operator()(const NodeBuildContext &) const
    {
        return value;
    }
};

inline InputSlotBinding inputSlot(std::string name)
{
    return {std::move(name)};
}

inline InputSlotsBinding inputSlots(std::string name)
{
    return {std::move(name)};
}

inline OutputSlotBinding outputSlot(std::string name)
{
    return {std::move(name)};
}

inline ContextTypeBinding contextType()
{
    return {};
}

template<typename T>
ParamBinding<T> param(std::string name, T fallback)
{
    return {std::move(name), std::move(fallback)};
}

template<typename T>
ValueBinding<T> value(T fixedValue)
{
    return {std::move(fixedValue)};
}

template<typename Node, typename... Bindings>
NodeRegistry::Factory nodeFactory(Bindings... bindings)
{
    static_assert(std::is_base_of_v<NodeBase, Node>, "Node 必须继承 GryFlux::NodeBase");
    return [bindings...](const NodeBuildContext &context) {
        return std::make_shared<Node>(bindings(context)...);
    };
}

template<typename Node, typename... Bindings>
void registerNode(NodeRegistry &registry, Descriptor descriptor, Bindings... bindings)
{
    registry.registerNode(std::move(descriptor).build(),
                          nodeFactory<Node>(std::move(bindings)...));
}

inline void registerNodeFactory(NodeRegistry &registry,
                                Descriptor descriptor,
                                NodeRegistry::Factory factory)
{
    registry.registerNode(std::move(descriptor).build(), std::move(factory));
}

template<typename PacketType, typename ContextType = None>
class TypedNode : public NodeBase
{
public:
    void execute(DataPacket &packet, Context &context) final
    {
        process(static_cast<PacketType &>(packet), static_cast<ContextType &>(context));
    }

protected:
    virtual void process(PacketType &packet, ContextType &context) = 0;
};

template<typename ContextType, typename Creator>
ContextRegistry::Factory contextFactory(Creator creator,
                                        std::string instanceParam = "instances",
                                        std::size_t defaultInstances = 1)
{
    static_assert(std::is_base_of_v<Context, ContextType>,
                  "ContextType 必须继承 GryFlux::Context");
    return [creator = std::move(creator),
            instanceParam = std::move(instanceParam),
            defaultInstances](const NodeParams &params) {
        const auto count = paramValue<std::size_t>(params, instanceParam, defaultInstances);
        std::vector<std::shared_ptr<Context>> result;
        result.reserve(count);
        for (std::size_t index = 0; index < count; ++index)
        {
            result.push_back(creator(index, params));
        }
        return result;
    };
}

template<typename ContextType, typename Creator>
void registerContext(ContextRegistry &registry,
                     ContextDescriptor descriptor,
                     Creator creator,
                     std::string instanceParam = "instances",
                     std::size_t defaultInstances = 1)
{
    registry.registerContext(
        std::move(descriptor),
        contextFactory<ContextType>(std::move(creator),
                                    std::move(instanceParam),
                                    defaultInstances));
}

} // namespace NodeLibrary
} // namespace GryFlux
