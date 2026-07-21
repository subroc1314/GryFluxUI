/*************************************************************************************************************************
 * GryFluxUI - 图配置加载器
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "framework/graph_config_loader.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <utility>

namespace GryFlux
{
namespace
{

struct JsonValue
{
    enum class Type
    {
        Null,
        Bool,
        Number,
        String,
        Array,
        Object
    };

    Type type = Type::Null;
    bool boolValue = false;
    double numberValue = 0.0;
    std::string stringValue;
    std::vector<JsonValue> arrayValue;
    std::map<std::string, JsonValue> objectValue;
};

class JsonParser
{
public:
    explicit JsonParser(const std::string &content)
        : content_(content)
    {
    }

    JsonValue parse()
    {
        // 这里保留一个小解析器，避免为图配置额外引入解析依赖。
        auto value = parseValue();
        skipWhitespace();
        if (pos_ != content_.size())
        {
            throw error("Unexpected trailing characters");
        }
        return value;
    }

private:
    JsonValue parseValue()
    {
        skipWhitespace();
        if (pos_ >= content_.size())
        {
            throw error("Unexpected end of JSON");
        }

        const char ch = content_[pos_];
        if (ch == '{')
        {
            return parseObject();
        }
        if (ch == '[')
        {
            return parseArray();
        }
        if (ch == '"')
        {
            JsonValue value;
            value.type = JsonValue::Type::String;
            value.stringValue = parseString();
            return value;
        }
        if (ch == '-' || std::isdigit(static_cast<unsigned char>(ch)))
        {
            return parseNumber();
        }
        if (matchLiteral("true"))
        {
            JsonValue value;
            value.type = JsonValue::Type::Bool;
            value.boolValue = true;
            return value;
        }
        if (matchLiteral("false"))
        {
            JsonValue value;
            value.type = JsonValue::Type::Bool;
            value.boolValue = false;
            return value;
        }
        if (matchLiteral("null"))
        {
            return JsonValue{};
        }

        throw error("Unexpected JSON token");
    }

    JsonValue parseObject()
    {
        expect('{');
        JsonValue value;
        value.type = JsonValue::Type::Object;

        skipWhitespace();
        if (consume('}'))
        {
            return value;
        }

        while (true)
        {
            skipWhitespace();
            if (pos_ >= content_.size() || content_[pos_] != '"')
            {
                throw error("Expected object key string");
            }
            std::string key = parseString();
            skipWhitespace();
            expect(':');
            value.objectValue.emplace(std::move(key), parseValue());
            skipWhitespace();
            if (consume('}'))
            {
                break;
            }
            expect(',');
        }

        return value;
    }

    JsonValue parseArray()
    {
        expect('[');
        JsonValue value;
        value.type = JsonValue::Type::Array;

        skipWhitespace();
        if (consume(']'))
        {
            return value;
        }

        while (true)
        {
            value.arrayValue.push_back(parseValue());
            skipWhitespace();
            if (consume(']'))
            {
                break;
            }
            expect(',');
        }

        return value;
    }

    std::string parseString()
    {
        expect('"');
        std::string out;
        while (pos_ < content_.size())
        {
            const char ch = content_[pos_++];
            if (ch == '"')
            {
                return out;
            }
            if (ch == '\\')
            {
                if (pos_ >= content_.size())
                {
                    throw error("Unterminated escape sequence");
                }
                const char escaped = content_[pos_++];
                switch (escaped)
                {
                case '"':
                case '\\':
                case '/':
                    out.push_back(escaped);
                    break;
                case 'b':
                    out.push_back('\b');
                    break;
                case 'f':
                    out.push_back('\f');
                    break;
                case 'n':
                    out.push_back('\n');
                    break;
                case 'r':
                    out.push_back('\r');
                    break;
                case 't':
                    out.push_back('\t');
                    break;
                default:
                    throw error("Unsupported string escape sequence");
                }
            }
            else
            {
                out.push_back(ch);
            }
        }
        throw error("Unterminated string");
    }

    JsonValue parseNumber()
    {
        const size_t start = pos_;
        if (content_[pos_] == '-')
        {
            pos_++;
        }
        while (pos_ < content_.size() && std::isdigit(static_cast<unsigned char>(content_[pos_])))
        {
            pos_++;
        }
        if (pos_ < content_.size() && content_[pos_] == '.')
        {
            pos_++;
            while (pos_ < content_.size() && std::isdigit(static_cast<unsigned char>(content_[pos_])))
            {
                pos_++;
            }
        }
        if (pos_ < content_.size() && (content_[pos_] == 'e' || content_[pos_] == 'E'))
        {
            pos_++;
            if (pos_ < content_.size() && (content_[pos_] == '+' || content_[pos_] == '-'))
            {
                pos_++;
            }
            while (pos_ < content_.size() && std::isdigit(static_cast<unsigned char>(content_[pos_])))
            {
                pos_++;
            }
        }

        JsonValue value;
        value.type = JsonValue::Type::Number;
        value.numberValue = std::stod(content_.substr(start, pos_ - start));
        return value;
    }

    void skipWhitespace()
    {
        while (pos_ < content_.size() && std::isspace(static_cast<unsigned char>(content_[pos_])))
        {
            pos_++;
        }
    }

    bool consume(char expected)
    {
        skipWhitespace();
        if (pos_ < content_.size() && content_[pos_] == expected)
        {
            pos_++;
            return true;
        }
        return false;
    }

    void expect(char expected)
    {
        skipWhitespace();
        if (pos_ >= content_.size() || content_[pos_] != expected)
        {
            throw error(std::string("Expected '") + expected + "'");
        }
        pos_++;
    }

    bool matchLiteral(const char *literal)
    {
        const std::string token(literal);
        if (content_.compare(pos_, token.size(), token) == 0)
        {
            pos_ += token.size();
            return true;
        }
        return false;
    }

    GraphConfigException error(const std::string &message) const
    {
        return GraphConfigException("json.parse",
                                    "JSON parse error at byte " + std::to_string(pos_) + ": " + message,
                                    pos_);
    }

    const std::string &content_;
    size_t pos_ = 0;
};

const JsonValue &requireField(const JsonValue &object, const std::string &name)
{
    if (object.type != JsonValue::Type::Object)
    {
        throw GraphConfigException("schema.expected_object",
                                   "Expected JSON object while reading field '" + name + "'",
                                   name);
    }
    auto it = object.objectValue.find(name);
    if (it == object.objectValue.end())
    {
        throw GraphConfigException("schema.missing_field",
                                   "Missing required JSON field '" + name + "'",
                                   name);
    }
    return it->second;
}

const JsonValue *optionalField(const JsonValue &object, const std::string &name)
{
    if (object.type != JsonValue::Type::Object)
    {
        return nullptr;
    }
    auto it = object.objectValue.find(name);
    return it == object.objectValue.end() ? nullptr : &it->second;
}

std::string asString(const JsonValue &value, const std::string &fieldName)
{
    if (value.type != JsonValue::Type::String)
    {
        throw GraphConfigException("schema.field_type",
                                   "Field '" + fieldName + "' must be a string",
                                   fieldName);
    }
    return value.stringValue;
}

size_t asNonNegativeSize(const JsonValue &value, const std::string &fieldName)
{
    if (value.type != JsonValue::Type::Number || !std::isfinite(value.numberValue) ||
        value.numberValue < 0.0 || std::floor(value.numberValue) != value.numberValue ||
        value.numberValue > static_cast<double>(std::numeric_limits<size_t>::max()))
    {
        throw GraphConfigException("schema.field_value",
                                   "Field '" + fieldName + "' must be a non-negative integer",
                                   fieldName);
    }
    return static_cast<size_t>(value.numberValue);
}

GraphRuntimeConfig parseRuntimeConfig(const JsonValue &value)
{
    if (value.type != JsonValue::Type::Object)
    {
        throw GraphConfigException("schema.field_type", "Graph runtime must be a JSON object", "runtime");
    }

    for (const auto &entry : value.objectValue)
    {
        if (entry.first != "thread_pool_size" && entry.first != "max_active_packets")
        {
            throw GraphConfigException("schema.unknown_field",
                                       "Unknown graph runtime field '" + entry.first + "'",
                                       entry.first);
        }
    }

    GraphRuntimeConfig runtime;
    if (const JsonValue *threadPoolSize = optionalField(value, "thread_pool_size"))
    {
        runtime.threadPoolSize = asNonNegativeSize(*threadPoolSize, "thread_pool_size");
    }
    if (const JsonValue *maxActivePackets = optionalField(value, "max_active_packets"))
    {
        runtime.maxActivePackets = asNonNegativeSize(*maxActivePackets, "max_active_packets");
    }
    return runtime;
}

ConfigNodeRole parseRole(const std::string &role)
{
    if (role == "input")
    {
        return ConfigNodeRole::Input;
    }
    if (role == "task")
    {
        return ConfigNodeRole::Task;
    }
    if (role == "output")
    {
        return ConfigNodeRole::Output;
    }
    throw GraphConfigException("schema.node_role", "Unknown node role '" + role + "'", "role");
}

NodeParamValue jsonToParamValue(const JsonValue &value)
{
    switch (value.type)
    {
    case JsonValue::Type::Bool:
        return value.boolValue;
    case JsonValue::Type::Number:
    {
        const double rounded = std::round(value.numberValue);
        if (std::abs(value.numberValue - rounded) < 1e-9)
        {
            return static_cast<int64_t>(rounded);
        }
        return value.numberValue;
    }
    case JsonValue::Type::String:
        return value.stringValue;
    case JsonValue::Type::Array:
    {
        bool allNumbers = true;
        bool allStrings = true;
        for (const auto &item : value.arrayValue)
        {
            allNumbers = allNumbers && item.type == JsonValue::Type::Number;
            allStrings = allStrings && item.type == JsonValue::Type::String;
        }
        if (allNumbers)
        {
            std::vector<double> values;
            values.reserve(value.arrayValue.size());
            for (const auto &item : value.arrayValue)
            {
                values.push_back(item.numberValue);
            }
            return values;
        }
        if (allStrings)
        {
            std::vector<std::string> values;
            values.reserve(value.arrayValue.size());
            for (const auto &item : value.arrayValue)
            {
                values.push_back(item.stringValue);
            }
            return values;
        }
        break;
    }
    case JsonValue::Type::Null:
    case JsonValue::Type::Object:
        break;
    }

    throw GraphConfigException("schema.param_value", "Unsupported JSON parameter value", "params");
}

NodeParams parseParams(const JsonValue &params)
{
    NodeParams nodeParams;
    if (params.type != JsonValue::Type::Object)
    {
        throw GraphConfigException("schema.field_type", "Node params must be a JSON object", "params");
    }

    for (const auto &entry : params.objectValue)
    {
        nodeParams.set(entry.first, jsonToParamValue(entry.second));
    }
    return nodeParams;
}

ConfigNode parseNode(const JsonValue &value)
{
    if (value.type != JsonValue::Type::Object)
    {
        throw GraphConfigException("schema.node_type", "Each graph node must be a JSON object", "nodes");
    }

    ConfigNode node;
    node.id = asString(requireField(value, "id"), "id");
    node.type = asString(requireField(value, "type"), "type");
    node.role = parseRole(asString(requireField(value, "role"), "role"));

    if (const JsonValue *context = optionalField(value, "context"))
    {
        node.contextType = asString(*context, "context");
    }

    if (const JsonValue *params = optionalField(value, "params"))
    {
        node.params = parseParams(*params);
    }

    return node;
}

ConfigEdge parseEdge(const JsonValue &value)
{
    if (value.type != JsonValue::Type::Object)
    {
        throw GraphConfigException("schema.edge_type", "Each graph edge must be a JSON object", "edges");
    }

    ConfigEdge edge;
    edge.fromNode = asString(requireField(value, "from"), "from");
    edge.fromPort = asString(requireField(value, "from_port"), "from_port");
    edge.toNode = asString(requireField(value, "to"), "to");
    edge.toPort = asString(requireField(value, "to_port"), "to_port");
    return edge;
}

} // 匿名命名空间

GraphConfigException::GraphConfigException(std::string code, std::string message, std::string fieldName)
    : std::runtime_error(std::move(message)),
      code_(std::move(code)),
      fieldName_(std::move(fieldName))
{
}

GraphConfigException::GraphConfigException(std::string code, std::string message, size_t byteOffset)
    : std::runtime_error(std::move(message)),
      code_(std::move(code)),
      byteOffset_(byteOffset),
      hasByteOffset_(true)
{
}

GraphConfig GraphConfigLoader::loadJsonFile(const std::string &filePath)
{
    std::ifstream input(filePath);
    if (!input)
    {
        throw GraphConfigException("file.open", "Failed to open graph config file '" + filePath + "'");
    }

    std::ostringstream buffer;
    buffer << input.rdbuf();
    return loadJsonString(buffer.str());
}

GraphConfig GraphConfigLoader::loadJsonString(const std::string &content)
{
    const JsonValue root = JsonParser(content).parse();
    if (root.type != JsonValue::Type::Object)
    {
        throw GraphConfigException("schema.root_type", "Graph config root must be a JSON object");
    }

    GraphConfig config;
    if (const JsonValue *runtime = optionalField(root, "runtime"))
    {
        config.runtime = parseRuntimeConfig(*runtime);
    }
    const JsonValue &nodes = requireField(root, "nodes");
    const JsonValue &edges = requireField(root, "edges");
    if (nodes.type != JsonValue::Type::Array)
    {
        throw GraphConfigException("schema.field_type", "Graph config field 'nodes' must be an array", "nodes");
    }
    if (edges.type != JsonValue::Type::Array)
    {
        throw GraphConfigException("schema.field_type", "Graph config field 'edges' must be an array", "edges");
    }

    config.nodes.reserve(nodes.arrayValue.size());
    for (const auto &node : nodes.arrayValue)
    {
        config.nodes.push_back(parseNode(node));
    }

    if (const JsonValue *nodeParams = optionalField(root, "node_params"))
    {
        if (nodeParams->type != JsonValue::Type::Object)
        {
            throw GraphConfigException("schema.field_type",
                                       "Graph config field 'node_params' must be an object",
                                       "node_params");
        }
        for (const auto &entry : nodeParams->objectValue)
        {
            auto nodeIt = std::find_if(config.nodes.begin(), config.nodes.end(), [&entry](const ConfigNode &node) {
                return node.id == entry.first;
            });
            if (nodeIt == config.nodes.end())
            {
                throw GraphConfigException("schema.unknown_node",
                                           "Top-level node_params references unknown node '" + entry.first + "'",
                                           entry.first);
            }
            const auto overrides = parseParams(entry.second);
            for (const auto &param : overrides.values())
            {
                nodeIt->params.set(param.first, param.second);
            }
        }
    }

    config.edges.reserve(edges.arrayValue.size());
    for (const auto &edge : edges.arrayValue)
    {
        config.edges.push_back(parseEdge(edge));
    }

    return config;
}

} // 命名空间 GryFlux
