#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 节点参数
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 图 JSON 加载和节点构造共享的类型化参数存储。
 *************************************************************************************************************************/

#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace GryFlux
{

using NodeParamValue = std::variant<bool, int64_t, double, std::string, std::vector<double>, std::vector<std::string>>;

class NodeParams
{
public:
    // 保持类型化访问，让节点工厂能尽早发现错误参数。
    bool contains(const std::string &name) const
    {
        return values_.find(name) != values_.end();
    }

    void set(const std::string &name, NodeParamValue value)
    {
        values_[name] = std::move(value);
    }

    const NodeParamValue &at(const std::string &name) const
    {
        auto it = values_.find(name);
        if (it == values_.end())
        {
            throw std::runtime_error("Node parameter '" + name + "' not found");
        }
        return it->second;
    }

    template<typename T>
    T get(const std::string &name) const
    {
        return std::get<T>(at(name));
    }

    template<typename T>
    T getOr(const std::string &name, const T &fallback) const
    {
        auto it = values_.find(name);
        if (it == values_.end())
        {
            return fallback;
        }
        return std::get<T>(it->second);
    }

    const std::unordered_map<std::string, NodeParamValue> &values() const
    {
        return values_;
    }

    bool operator==(const NodeParams &other) const
    {
        return values_ == other.values_;
    }

    bool operator!=(const NodeParams &other) const
    {
        return !(*this == other);
    }

private:
    std::unordered_map<std::string, NodeParamValue> values_;
};

enum class ParamType
{
    Bool,
    Int,
    Float,
    String,
    FloatList,
    StringList
};

struct ParamDesc
{
    // 可选默认值和范围元数据会直接展示到界面控件。
    std::string name;
    ParamType type = ParamType::String;
    NodeParamValue defaultValue = std::string();
    bool hasDefault = false;
    double minValue = 0.0;
    double maxValue = 0.0;
    bool hasRange = false;
};

inline ParamDesc makeBoolParam(const std::string &name, bool defaultValue)
{
    ParamDesc desc;
    desc.name = name;
    desc.type = ParamType::Bool;
    desc.defaultValue = defaultValue;
    desc.hasDefault = true;
    return desc;
}

inline ParamDesc makeIntParam(const std::string &name, int64_t defaultValue, double minValue, double maxValue)
{
    ParamDesc desc;
    desc.name = name;
    desc.type = ParamType::Int;
    desc.defaultValue = defaultValue;
    desc.hasDefault = true;
    desc.minValue = minValue;
    desc.maxValue = maxValue;
    desc.hasRange = true;
    return desc;
}

inline ParamDesc makeFloatParam(const std::string &name, double defaultValue, double minValue, double maxValue)
{
    ParamDesc desc;
    desc.name = name;
    desc.type = ParamType::Float;
    desc.defaultValue = defaultValue;
    desc.hasDefault = true;
    desc.minValue = minValue;
    desc.maxValue = maxValue;
    desc.hasRange = true;
    return desc;
}

inline ParamDesc makeStringParam(const std::string &name, const std::string &defaultValue)
{
    ParamDesc desc;
    desc.name = name;
    desc.type = ParamType::String;
    desc.defaultValue = defaultValue;
    desc.hasDefault = true;
    return desc;
}

} // 命名空间 GryFlux
