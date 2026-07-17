/*************************************************************************************************************************
 * GryFluxUI - 节点描述序列化
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/node_descriptor_json.h"
#include <iomanip>
#include <sstream>
#include <type_traits>

namespace GryFlux
{
namespace
{

std::string escapeJson(const std::string &value)
{
    std::ostringstream out;
    for (char ch : value)
    {
        switch (ch)
        {
        case '"':
            out << "\\\"";
            break;
        case '\\':
            out << "\\\\";
            break;
        case '\b':
            out << "\\b";
            break;
        case '\f':
            out << "\\f";
            break;
        case '\n':
            out << "\\n";
            break;
        case '\r':
            out << "\\r";
            break;
        case '\t':
            out << "\\t";
            break;
        default:
            out << ch;
            break;
        }
    }
    return out.str();
}

const char *toString(ParamType type)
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

std::string paramValueToJson(const NodeParamValue &value)
{
    // 变体类型让描述默认值在最终输出配置文本前保持类型信息。
    std::ostringstream out;
    std::visit(
        [&out](const auto &typedValue) {
            using T = std::decay_t<decltype(typedValue)>;
            if constexpr (std::is_same<T, bool>::value)
            {
                out << (typedValue ? "true" : "false");
            }
            else if constexpr (std::is_same<T, int64_t>::value)
            {
                out << typedValue;
            }
            else if constexpr (std::is_same<T, double>::value)
            {
                out << std::setprecision(15) << typedValue;
            }
            else if constexpr (std::is_same<T, std::string>::value)
            {
                out << "\"" << escapeJson(typedValue) << "\"";
            }
            else if constexpr (std::is_same<T, std::vector<double>>::value)
            {
                out << "[";
                for (size_t i = 0; i < typedValue.size(); ++i)
                {
                    if (i > 0)
                    {
                        out << ", ";
                    }
                    out << std::setprecision(15) << typedValue[i];
                }
                out << "]";
            }
            else if constexpr (std::is_same<T, std::vector<std::string>>::value)
            {
                out << "[";
                for (size_t i = 0; i < typedValue.size(); ++i)
                {
                    if (i > 0)
                    {
                        out << ", ";
                    }
                    out << "\"" << escapeJson(typedValue[i]) << "\"";
                }
                out << "]";
            }
        },
        value);
    return out.str();
}

void writePorts(std::ostringstream &out, const std::vector<PortDesc> &ports)
{
    out << "[";
    for (size_t i = 0; i < ports.size(); ++i)
    {
        const auto &port = ports[i];
        if (i > 0)
        {
            out << ", ";
        }
        out << "{";
        out << "\"name\": \"" << escapeJson(port.name) << "\", ";
        out << "\"type\": \"" << toString(port.type) << "\", ";
        out << "\"variadic\": " << (port.variadic ? "true" : "false");
        out << "}";
    }
    out << "]";
}

void writeParams(std::ostringstream &out, const std::vector<ParamDesc> &params)
{
    out << "[";
    for (size_t i = 0; i < params.size(); ++i)
    {
        const auto &param = params[i];
        if (i > 0)
        {
            out << ", ";
        }
        out << "{";
        out << "\"name\": \"" << escapeJson(param.name) << "\", ";
        out << "\"type\": \"" << toString(param.type) << "\"";
        if (param.hasDefault)
        {
            out << ", \"default\": " << paramValueToJson(param.defaultValue);
        }
        if (param.hasRange)
        {
            out << ", \"min\": " << std::setprecision(15) << param.minValue;
            out << ", \"max\": " << std::setprecision(15) << param.maxValue;
        }
        out << "}";
    }
    out << "]";
}

} // 匿名命名空间

std::string nodeDescriptorToJson(const NodeDescriptor &descriptor)
{
    std::ostringstream out;
    out << "{";
    out << "\"type\": \"" << escapeJson(descriptor.type) << "\", ";
    out << "\"display_name\": \"" << escapeJson(descriptor.displayName) << "\", ";
    out << "\"category\": \"" << escapeJson(descriptor.category) << "\", ";
    out << "\"context_contract\": \"" << escapeJson(descriptor.contextContract) << "\", ";
    out << "\"stateful\": " << (descriptor.stateful ? "true" : "false") << ", ";
    out << "\"inputs\": ";
    writePorts(out, descriptor.inputs);
    out << ", \"outputs\": ";
    writePorts(out, descriptor.outputs);
    out << ", \"params\": ";
    writeParams(out, descriptor.params);
    out << "}";
    return out.str();
}

std::string nodeDescriptorsToJson(const std::vector<NodeDescriptor> &descriptors)
{
    std::ostringstream out;
    out << "{";
    out << "\"nodes\": [";
    for (size_t i = 0; i < descriptors.size(); ++i)
    {
        if (i > 0)
        {
            out << ", ";
        }
        out << nodeDescriptorToJson(descriptors[i]);
    }
    out << "]}";
    return out.str();
}

} // 命名空间 GryFlux
