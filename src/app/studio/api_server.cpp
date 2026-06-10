/*************************************************************************************************************************
 * GryFluxUI - 接口服务
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 为界面集成提供轻量控制面网络接口：
 * - GET  /api/health
 * - GET  /api/nodes
 * - GET  /api/graphs
 * - GET  /api/graphs/compiled
 * - GET  /api/graphs/load/<name>
 * - POST /api/graphs/validate
 * - POST /api/graphs/compile
 * - POST /api/graphs/compiled/clear
 * - POST /api/graphs/save/<name>
 * - POST /api/pipeline/run
 * - POST /api/pipeline/run/<graph_id>
 *************************************************************************************************************************/

#include "framework/graph_config_loader.h"
#include "framework/graph_compiler.h"
#include "framework/node_descriptor_json.h"
#include "framework/node_registry.h"
#include "example_pipeline_runtime.h"
#include "register_example_nodes.h"

#ifdef GRYFLUX_WITH_OPENCV
#include "custom_image_nodes.h"
#include "image_example_nodes.h"
#include "image_pipeline_runtime.h"
#endif

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cctype>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <netinet/in.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <type_traits>
#include <unistd.h>
#include <unordered_map>
#include <variant>
#include <vector>

namespace
{

volatile std::sig_atomic_t g_running = 1;
const char *kSavedGraphDir = "graph_configs";
const char *kExampleGraphDir = "src/app/example/config";
constexpr size_t kMaxCompiledGraphs = 32;

void handleSignal(int)
{
    g_running = 0;
}

std::string jsonEscape(const std::string &value)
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

struct HttpRequest
{
    std::string method;
    std::string path;
    std::unordered_map<std::string, std::string> headers;
    std::string body;
};

struct CachedCompiledGraph
{
    GryFlux::CompiledGraph compiled;
    uint64_t lastUsed = 0;
};

struct CompiledGraphCache
{
    std::unordered_map<std::string, CachedCompiledGraph> entries;
    uint64_t clock = 0;
    size_t maxEntries = kMaxCompiledGraphs;
};

struct ApiRuntimeHandlers
{
    const GryFlux::NodeRegistry *registry = nullptr;
    CompiledGraphCache *compiledGraphCache = nullptr;
    std::function<std::string(const std::string &graphJson)> runPipeline;
};

std::string lower(std::string value)
{
    for (auto &ch : value)
    {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
}

std::string trim(const std::string &value)
{
    const auto start = value.find_first_not_of(" \t\r\n");
    if (start == std::string::npos)
    {
        return "";
    }
    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(start, end - start + 1);
}

std::string urlDecode(const std::string &value)
{
    std::string out;
    out.reserve(value.size());
    for (size_t i = 0; i < value.size(); ++i)
    {
        if (value[i] == '%' && i + 2 < value.size())
        {
            const auto hex = value.substr(i + 1, 2);
            char *end = nullptr;
            const long decoded = std::strtol(hex.c_str(), &end, 16);
            if (end && *end == '\0')
            {
                out.push_back(static_cast<char>(decoded));
                i += 2;
                continue;
            }
        }
        if (value[i] == '+')
        {
            out.push_back(' ');
        }
        else
        {
            out.push_back(value[i]);
        }
    }
    return out;
}

HttpRequest parseRequest(const std::string &raw)
{
    const auto headerEnd = raw.find("\r\n\r\n");
    if (headerEnd == std::string::npos)
    {
        throw std::runtime_error("Malformed HTTP request");
    }

    HttpRequest request;
    std::istringstream stream(raw.substr(0, headerEnd));
    std::string line;
    if (!std::getline(stream, line))
    {
        throw std::runtime_error("Empty HTTP request");
    }
    if (!line.empty() && line.back() == '\r')
    {
        line.pop_back();
    }

    std::istringstream requestLine(line);
    requestLine >> request.method >> request.path;
    const auto queryStart = request.path.find('?');
    if (queryStart != std::string::npos)
    {
        request.path = request.path.substr(0, queryStart);
    }

    while (std::getline(stream, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        const auto colon = line.find(':');
        if (colon == std::string::npos)
        {
            continue;
        }
        request.headers[lower(trim(line.substr(0, colon)))] = trim(line.substr(colon + 1));
    }

    request.body = raw.substr(headerEnd + 4);
    return request;
}

size_t contentLength(const std::string &buffer)
{
    const auto headerEnd = buffer.find("\r\n\r\n");
    if (headerEnd == std::string::npos)
    {
        return 0;
    }

    std::istringstream stream(buffer.substr(0, headerEnd));
    std::string line;
    while (std::getline(stream, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        const auto colon = line.find(':');
        if (colon == std::string::npos)
        {
            continue;
        }
        if (lower(trim(line.substr(0, colon))) == "content-length")
        {
            return static_cast<size_t>(std::stoul(trim(line.substr(colon + 1))));
        }
    }
    return 0;
}

std::string readRequest(int clientFd)
{
    std::string buffer;
    char chunk[4096];

    while (buffer.find("\r\n\r\n") == std::string::npos)
    {
        const ssize_t n = recv(clientFd, chunk, sizeof(chunk), 0);
        if (n <= 0)
        {
            break;
        }
        buffer.append(chunk, static_cast<size_t>(n));
    }

    const auto headerEnd = buffer.find("\r\n\r\n");
    if (headerEnd == std::string::npos)
    {
        return buffer;
    }

    const size_t bodyStart = headerEnd + 4;
    const size_t expectedBodySize = contentLength(buffer);
    while (buffer.size() < bodyStart + expectedBodySize)
    {
        const ssize_t n = recv(clientFd, chunk, sizeof(chunk), 0);
        if (n <= 0)
        {
            break;
        }
        buffer.append(chunk, static_cast<size_t>(n));
    }

    return buffer;
}

void sendResponse(int clientFd,
                  int status,
                  const std::string &statusText,
                  const std::string &body,
                  const std::string &contentType = "application/json")
{
    std::ostringstream response;
    response << "HTTP/1.1 " << status << " " << statusText << "\r\n";
    response << "Content-Type: " << contentType << "\r\n";
    response << "Access-Control-Allow-Origin: *\r\n";
    response << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n";
    response << "Access-Control-Allow-Headers: Content-Type\r\n";
    response << "Content-Length: " << body.size() << "\r\n";
    response << "Connection: close\r\n\r\n";
    response << body;

    const std::string payload = response.str();
    send(clientFd, payload.data(), payload.size(), 0);
}

std::string readTextFile(const std::string &path)
{
    std::ifstream input(path);
    if (!input)
    {
        throw std::runtime_error("Failed to open file '" + path + "'");
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

void writeTextFile(const std::string &path, const std::string &content)
{
    std::ofstream output(path, std::ios::trunc);
    if (!output)
    {
        throw std::runtime_error("Failed to write file '" + path + "'");
    }
    output << content;
}

void ensureDirectory(const std::string &path)
{
    struct stat info
    {
    };
    if (stat(path.c_str(), &info) == 0)
    {
        if (!S_ISDIR(info.st_mode))
        {
            throw std::runtime_error("'" + path + "' exists but is not a directory");
        }
        return;
    }
    if (mkdir(path.c_str(), 0755) != 0 && errno != EEXIST)
    {
        throw std::runtime_error("Failed to create directory '" + path + "': " + std::strerror(errno));
    }
}

std::string sanitizeGraphName(std::string name)
{
    name = urlDecode(std::move(name));
    if (name.size() > 5 && name.substr(name.size() - 5) == ".json")
    {
        name = name.substr(0, name.size() - 5);
    }
    if (name.empty())
    {
        throw std::runtime_error("Graph name is required");
    }
    if (name.size() > 80)
    {
        throw std::runtime_error("Graph name is too long");
    }
    for (char ch : name)
    {
        const bool ok = std::isalnum(static_cast<unsigned char>(ch)) || ch == '_' || ch == '-';
        if (!ok)
        {
            throw std::runtime_error("Graph name may only contain letters, numbers, '_' and '-'");
        }
    }
    return name;
}

bool fileExists(const std::string &path)
{
    struct stat info
    {
    };
    return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
}

std::string savedGraphPath(const std::string &name)
{
    return std::string(kSavedGraphDir) + "/" + name + ".json";
}

std::string exampleGraphPath(const std::string &name)
{
    return std::string(kExampleGraphDir) + "/" + name + ".json";
}

std::string graphNameFromPath(const std::string &path, const std::string &prefix)
{
    if (path.rfind(prefix, 0) != 0)
    {
        throw std::runtime_error("Malformed graph API path");
    }
    return sanitizeGraphName(path.substr(prefix.size()));
}

void appendGraphListEntries(std::ostringstream &out, bool &first, const std::string &source, const std::vector<std::string> &names)
{
    for (const auto &name : names)
    {
        if (!first)
        {
            out << ", ";
        }
        first = false;
        out << "{\"name\": \"" << jsonEscape(name) << "\", \"source\": \"" << jsonEscape(source) << "\"}";
    }
}

std::vector<std::string> listSavedGraphs()
{
    std::vector<std::string> names;
    DIR *dir = opendir(kSavedGraphDir);
    if (!dir)
    {
        return names;
    }

    while (auto *entry = readdir(dir))
    {
        const std::string fileName = entry->d_name;
        if (fileName.size() > 5 && fileName.substr(fileName.size() - 5) == ".json")
        {
            try
            {
                names.push_back(sanitizeGraphName(fileName));
            }
            catch (const std::exception &)
            {
            }
        }
    }
    closedir(dir);
    std::sort(names.begin(), names.end());
    return names;
}

std::string listGraphsJson()
{
    std::ostringstream out;
    out << "{\"graphs\": [";
    bool first = true;
    appendGraphListEntries(out, first, "example", {"example_graph", "image_graph"});
    appendGraphListEntries(out, first, "saved", listSavedGraphs());
    out << "]}";
    return out.str();
}

std::string loadGraphJsonByName(const std::string &rawName)
{
    const auto name = sanitizeGraphName(rawName);
    const auto savedPath = savedGraphPath(name);
    if (fileExists(savedPath))
    {
        return readTextFile(savedPath);
    }
    const auto builtInPath = exampleGraphPath(name);
    if (fileExists(builtInPath))
    {
        return readTextFile(builtInPath);
    }
    throw std::runtime_error("Graph '" + name + "' not found");
}

std::string saveGraphJsonByName(const ApiRuntimeHandlers &runtime, const std::string &rawName, const std::string &body)
{
    const auto name = sanitizeGraphName(rawName);
    GryFlux::GraphCompiler compiler(*runtime.registry);
    compiler.compile(GryFlux::GraphConfigLoader::loadJsonString(body));

    ensureDirectory(kSavedGraphDir);
    writeTextFile(savedGraphPath(name), body);

    std::ostringstream out;
    out << "{\"ok\": true, \"name\": \"" << jsonEscape(name) << "\"}";
    return out.str();
}

const char *configRoleToString(GryFlux::ConfigNodeRole role)
{
    switch (role)
    {
    case GryFlux::ConfigNodeRole::Input:
        return "input";
    case GryFlux::ConfigNodeRole::Task:
        return "task";
    case GryFlux::ConfigNodeRole::Output:
        return "output";
    }
    return "task";
}

std::string canonicalParamValue(const GryFlux::NodeParamValue &value)
{
    return std::visit(
        [](const auto &v) {
            using T = std::decay_t<decltype(v)>;
            std::ostringstream out;
            if constexpr (std::is_same_v<T, bool>)
            {
                out << (v ? "true" : "false");
            }
            else if constexpr (std::is_same_v<T, int64_t>)
            {
                out << v;
            }
            else if constexpr (std::is_same_v<T, double>)
            {
                out << std::setprecision(17) << v;
            }
            else if constexpr (std::is_same_v<T, std::string>)
            {
                out << '"' << jsonEscape(v) << '"';
            }
            else
            {
                out << "[";
                for (size_t i = 0; i < v.size(); ++i)
                {
                    if (i > 0)
                    {
                        out << ",";
                    }
                    if constexpr (std::is_same_v<T, std::vector<double>>)
                    {
                        out << std::setprecision(17) << v[i];
                    }
                    else
                    {
                        out << '"' << jsonEscape(v[i]) << '"';
                    }
                }
                out << "]";
            }
            return out.str();
        },
        value);
}

std::string canonicalGraphConfig(const GryFlux::GraphConfig &config)
{
    std::ostringstream out;
    out << "nodes:";
    for (const auto &node : config.nodes)
    {
        out << node.id << "|" << node.type << "|" << configRoleToString(node.role) << "|params:";
        std::vector<std::string> paramNames;
        paramNames.reserve(node.params.values().size());
        for (const auto &entry : node.params.values())
        {
            paramNames.push_back(entry.first);
        }
        std::sort(paramNames.begin(), paramNames.end());
        for (const auto &name : paramNames)
        {
            out << name << "=" << canonicalParamValue(node.params.at(name)) << ";";
        }
        out << "\n";
    }

    out << "edges:";
    for (const auto &edge : config.edges)
    {
        out << edge.fromNode << "." << edge.fromPort << "->" << edge.toNode << "." << edge.toPort << "\n";
    }
    return out.str();
}

std::string graphIdForCanonicalConfig(const GryFlux::GraphConfig &config)
{
    std::ostringstream out;
    out << "g_" << std::hex << std::setw(16) << std::setfill('0') << std::hash<std::string>{}(canonicalGraphConfig(config));
    return out.str();
}

void appendSlotCountsJson(std::ostringstream &out, const GryFlux::SlotCounts &counts);

void touchCompiledGraph(CompiledGraphCache &cache,
                        std::unordered_map<std::string, CachedCompiledGraph>::iterator it)
{
    it->second.lastUsed = ++cache.clock;
}

void evictOldCompiledGraphs(CompiledGraphCache &cache)
{
    while (cache.entries.size() > cache.maxEntries)
    {
        auto oldest = std::min_element(cache.entries.begin(), cache.entries.end(), [](const auto &a, const auto &b) {
            return a.second.lastUsed < b.second.lastUsed;
        });
        if (oldest == cache.entries.end())
        {
            return;
        }
        cache.entries.erase(oldest);
    }
}

std::string compiledGraphCacheToJson(const CompiledGraphCache &cache)
{
    std::vector<std::pair<std::string, const CachedCompiledGraph *>> entries;
    entries.reserve(cache.entries.size());
    for (const auto &entry : cache.entries)
    {
        entries.emplace_back(entry.first, &entry.second);
    }
    std::sort(entries.begin(), entries.end(), [](const auto &a, const auto &b) {
        return a.second->lastUsed > b.second->lastUsed;
    });

    std::ostringstream out;
    out << "{";
    out << "\"ok\": true, ";
    out << "\"size\": " << entries.size() << ", ";
    out << "\"max_size\": " << cache.maxEntries << ", ";
    out << "\"graphs\": [";
    for (size_t i = 0; i < entries.size(); ++i)
    {
        if (i > 0)
        {
            out << ", ";
        }
        const auto &id = entries[i].first;
        const auto &cached = *entries[i].second;
        out << "{";
        out << "\"graph_id\": \"" << jsonEscape(id) << "\", ";
        out << "\"last_used\": " << cached.lastUsed << ", ";
        out << "\"node_count\": " << cached.compiled.topologicalNodeIds.size() << ", ";
        appendSlotCountsJson(out, cached.compiled.slotCounts);
        out << "}";
    }
    out << "]}";
    return out.str();
}

std::string clearCompiledGraphCache(CompiledGraphCache &cache)
{
    const auto cleared = cache.entries.size();
    cache.entries.clear();
    std::ostringstream out;
    out << "{\"ok\": true, \"cleared\": " << cleared << "}";
    return out.str();
}

void appendSlotCountsJson(std::ostringstream &out, const GryFlux::SlotCounts &counts)
{
    out << "\"slots\": {";
    out << "\"images\": " << counts.images << ", ";
    out << "\"tensors\": " << counts.tensors << ", ";
    out << "\"detections\": " << counts.detections << ", ";
    out << "\"tracks\": " << counts.tracks << ", ";
    out << "\"metadata\": " << counts.metadata << ", ";
    out << "\"scalars\": " << counts.scalars;
    out << "}";
}

void sendUiIndex(int clientFd)
{
    sendResponse(clientFd,
                 200,
                 "OK",
                 readTextFile("src/app/studio/ui/index.html"),
                 "text/html; charset=utf-8");
}

std::string validateGraphJson(const ApiRuntimeHandlers &runtime, const std::string &body)
{
    GryFlux::GraphCompiler compiler(*runtime.registry);
    auto compiled = compiler.compile(GryFlux::GraphConfigLoader::loadJsonString(body));

    std::ostringstream out;
    out << "{";
    out << "\"ok\": true, ";
    out << "\"node_count\": " << compiled.topologicalNodeIds.size() << ", ";
    appendSlotCountsJson(out, compiled.slotCounts);
    out << "}";
    return out.str();
}

bool hasTypedSlots(const GryFlux::SlotCounts &counts)
{
    return counts.images > 0 || counts.tensors > 0 || counts.detections > 0 ||
           counts.tracks > 0 || counts.metadata > 0 || counts.scalars > 0;
}

std::string runApiCompiledPipelineJson(const GryFlux::NodeRegistry &registry, const GryFlux::CompiledGraph &compiled);

std::string runApiPipelineJson(const GryFlux::NodeRegistry &registry, const std::string &body)
{
    GryFlux::GraphCompiler compiler(registry);
    auto compiled = compiler.compile(GryFlux::GraphConfigLoader::loadJsonString(body));
    return runApiCompiledPipelineJson(registry, compiled);
}

std::string runApiCompiledPipelineJson(const GryFlux::NodeRegistry &registry, const GryFlux::CompiledGraph &compiled)
{

    if (hasTypedSlots(compiled.slotCounts))
    {
#ifdef GRYFLUX_WITH_OPENCV
        if (compiled.slotCounts.images > 0)
        {
            return imagePipelineRunResultToJson(runImagePipelineFromCompiled(registry, compiled));
        }
#endif
        throw std::runtime_error("No API runtime is registered for this typed SlotPacket graph");
    }

    return examplePipelineRunResultToJson(runExamplePipelineFromCompiled(registry, compiled));
}

std::string compileGraphJson(ApiRuntimeHandlers &runtime, const std::string &body)
{
    if (!runtime.compiledGraphCache)
    {
        throw std::runtime_error("Compiled graph cache is not configured");
    }

    auto &cache = *runtime.compiledGraphCache;
    const auto config = GryFlux::GraphConfigLoader::loadJsonString(body);
    const auto graphId = graphIdForCanonicalConfig(config);
    auto cachedIt = cache.entries.find(graphId);
    if (cachedIt != cache.entries.end())
    {
        touchCompiledGraph(cache, cachedIt);
        std::ostringstream out;
        out << "{";
        out << "\"ok\": true, ";
        out << "\"graph_id\": \"" << jsonEscape(graphId) << "\", ";
        out << "\"cached\": true, ";
        out << "\"cache_size\": " << cache.entries.size() << ", ";
        out << "\"max_cache_size\": " << cache.maxEntries << ", ";
        out << "\"node_count\": " << cachedIt->second.compiled.topologicalNodeIds.size() << ", ";
        appendSlotCountsJson(out, cachedIt->second.compiled.slotCounts);
        out << "}";
        return out.str();
    }

    GryFlux::GraphCompiler compiler(*runtime.registry);
    auto compiled = compiler.compile(config);
    cache.entries[graphId] = CachedCompiledGraph{compiled, ++cache.clock};
    evictOldCompiledGraphs(cache);

    std::ostringstream out;
    out << "{";
    out << "\"ok\": true, ";
    out << "\"graph_id\": \"" << jsonEscape(graphId) << "\", ";
    out << "\"cached\": false, ";
    out << "\"cache_size\": " << cache.entries.size() << ", ";
    out << "\"max_cache_size\": " << cache.maxEntries << ", ";
    out << "\"node_count\": " << compiled.topologicalNodeIds.size() << ", ";
    appendSlotCountsJson(out, compiled.slotCounts);
    out << "}";
    return out.str();
}

std::string runCachedPipelineJson(const ApiRuntimeHandlers &runtime, const std::string &rawGraphId)
{
    if (!runtime.compiledGraphCache)
    {
        throw std::runtime_error("Compiled graph cache is not configured");
    }

    auto &cache = *runtime.compiledGraphCache;
    const auto graphId = urlDecode(rawGraphId);
    auto it = cache.entries.find(graphId);
    if (it == cache.entries.end())
    {
        throw std::runtime_error("Compiled graph '" + graphId + "' not found");
    }
    touchCompiledGraph(cache, it);
    return runApiCompiledPipelineJson(*runtime.registry, it->second.compiled);
}

std::string graphCompileErrorToJson(const GryFlux::GraphCompileException &e)
{
    std::ostringstream out;
    out << "{";
    out << "\"ok\": false, ";
    out << "\"code\": \"" << jsonEscape(e.code()) << "\", ";
    out << "\"error\": \"" << jsonEscape(e.what()) << "\"";
    if (!e.nodeId().empty())
    {
        out << ", \"node\": \"" << jsonEscape(e.nodeId()) << "\"";
    }
    if (!e.portName().empty())
    {
        out << ", \"port\": \"" << jsonEscape(e.portName()) << "\"";
        if (e.code().rfind("param.", 0) == 0)
        {
            out << ", \"param\": \"" << jsonEscape(e.portName()) << "\"";
        }
    }
    if (!e.edge().empty())
    {
        out << ", \"edge\": \"" << jsonEscape(e.edge()) << "\"";
    }
    out << "}";
    return out.str();
}

std::string graphConfigErrorToJson(const GryFlux::GraphConfigException &e)
{
    std::ostringstream out;
    out << "{";
    out << "\"ok\": false, ";
    out << "\"code\": \"" << jsonEscape(e.code()) << "\", ";
    out << "\"error\": \"" << jsonEscape(e.what()) << "\"";
    if (!e.fieldName().empty())
    {
        out << ", \"field\": \"" << jsonEscape(e.fieldName()) << "\"";
    }
    if (e.hasByteOffset())
    {
        out << ", \"byte\": " << e.byteOffset();
    }
    out << "}";
    return out.str();
}

void handleClient(int clientFd, ApiRuntimeHandlers &runtime)
{
    try
    {
        if (!runtime.registry)
        {
            throw std::runtime_error("API runtime registry is null");
        }

        const HttpRequest request = parseRequest(readRequest(clientFd));

        if (request.method == "OPTIONS")
        {
            sendResponse(clientFd, 200, "OK", "{\"ok\": true}");
        }
        else if (request.method == "GET" && request.path == "/api/health")
        {
            sendResponse(clientFd, 200, "OK", "{\"ok\": true}");
        }
        else if (request.method == "GET" && request.path == "/api/nodes")
        {
            sendResponse(clientFd, 200, "OK", GryFlux::nodeDescriptorsToJson(runtime.registry->listDescriptors()));
        }
        else if (request.method == "GET" && request.path == "/api/graphs")
        {
            sendResponse(clientFd, 200, "OK", listGraphsJson());
        }
        else if (request.method == "GET" && request.path == "/api/graphs/compiled")
        {
            if (!runtime.compiledGraphCache)
            {
                throw std::runtime_error("Compiled graph cache is not configured");
            }
            sendResponse(clientFd, 200, "OK", compiledGraphCacheToJson(*runtime.compiledGraphCache));
        }
        else if (request.method == "GET" && request.path.rfind("/api/graphs/load/", 0) == 0)
        {
            sendResponse(clientFd,
                         200,
                         "OK",
                         loadGraphJsonByName(graphNameFromPath(request.path, "/api/graphs/load/")));
        }
        else if (request.method == "GET" &&
                 (request.path == "/" || request.path == "/ui" || request.path == "/ui/" ||
                  request.path == "/ui/index.html"))
        {
            sendUiIndex(clientFd);
        }
        else if (request.method == "POST" && request.path == "/api/graphs/validate")
        {
            try
            {
                sendResponse(clientFd, 200, "OK", validateGraphJson(runtime, request.body));
            }
            catch (const GryFlux::GraphCompileException &e)
            {
                sendResponse(clientFd, 400, "Bad Request", graphCompileErrorToJson(e));
            }
            catch (const GryFlux::GraphConfigException &e)
            {
                sendResponse(clientFd, 400, "Bad Request", graphConfigErrorToJson(e));
            }
            catch (const std::exception &e)
            {
                sendResponse(clientFd, 400, "Bad Request",
                             "{\"ok\": false, \"error\": \"" + jsonEscape(e.what()) + "\"}");
            }
        }
        else if (request.method == "POST" && request.path == "/api/graphs/compile")
        {
            try
            {
                sendResponse(clientFd, 200, "OK", compileGraphJson(runtime, request.body));
            }
            catch (const GryFlux::GraphCompileException &e)
            {
                sendResponse(clientFd, 400, "Bad Request", graphCompileErrorToJson(e));
            }
            catch (const GryFlux::GraphConfigException &e)
            {
                sendResponse(clientFd, 400, "Bad Request", graphConfigErrorToJson(e));
            }
            catch (const std::exception &e)
            {
                sendResponse(clientFd, 400, "Bad Request",
                             "{\"ok\": false, \"error\": \"" + jsonEscape(e.what()) + "\"}");
            }
        }
        else if (request.method == "POST" && request.path == "/api/graphs/compiled/clear")
        {
            if (!runtime.compiledGraphCache)
            {
                throw std::runtime_error("Compiled graph cache is not configured");
            }
            sendResponse(clientFd, 200, "OK", clearCompiledGraphCache(*runtime.compiledGraphCache));
        }
        else if (request.method == "POST" && request.path.rfind("/api/graphs/save/", 0) == 0)
        {
            try
            {
                sendResponse(clientFd,
                             200,
                             "OK",
                             saveGraphJsonByName(runtime,
                                                 graphNameFromPath(request.path, "/api/graphs/save/"),
                                                 request.body));
            }
            catch (const GryFlux::GraphCompileException &e)
            {
                sendResponse(clientFd, 400, "Bad Request", graphCompileErrorToJson(e));
            }
            catch (const GryFlux::GraphConfigException &e)
            {
                sendResponse(clientFd, 400, "Bad Request", graphConfigErrorToJson(e));
            }
            catch (const std::exception &e)
            {
                sendResponse(clientFd, 400, "Bad Request",
                             "{\"ok\": false, \"error\": \"" + jsonEscape(e.what()) + "\"}");
            }
        }
        else if (request.method == "POST" && request.path == "/api/pipeline/run")
        {
            try
            {
                if (!runtime.runPipeline)
                {
                    throw std::runtime_error("API runtime runPipeline handler is not configured");
                }
                sendResponse(clientFd, 200, "OK", runtime.runPipeline(request.body));
            }
            catch (const GryFlux::GraphCompileException &e)
            {
                sendResponse(clientFd, 400, "Bad Request", graphCompileErrorToJson(e));
            }
            catch (const GryFlux::GraphConfigException &e)
            {
                sendResponse(clientFd, 400, "Bad Request", graphConfigErrorToJson(e));
            }
            catch (const std::exception &e)
            {
                sendResponse(clientFd, 400, "Bad Request",
                             "{\"ok\": false, \"error\": \"" + jsonEscape(e.what()) + "\"}");
            }
        }
        else if (request.method == "POST" && request.path.rfind("/api/pipeline/run/", 0) == 0)
        {
            try
            {
                sendResponse(clientFd,
                             200,
                             "OK",
                             runCachedPipelineJson(runtime, request.path.substr(std::string("/api/pipeline/run/").size())));
            }
            catch (const std::exception &e)
            {
                sendResponse(clientFd, 400, "Bad Request",
                             "{\"ok\": false, \"error\": \"" + jsonEscape(e.what()) + "\"}");
            }
        }
        else
        {
            sendResponse(clientFd, 404, "Not Found", "{\"ok\": false, \"error\": \"not found\"}");
        }
    }
    catch (const std::exception &e)
    {
        sendResponse(clientFd, 400, "Bad Request",
                     "{\"ok\": false, \"error\": \"" + jsonEscape(e.what()) + "\"}");
    }
}

int parsePort(int argc, char **argv)
{
    for (int i = 1; i + 1 < argc; ++i)
    {
        if (std::string(argv[i]) == "--port")
        {
            return std::stoi(argv[i + 1]);
        }
    }
    return 18080;
}

} // 匿名命名空间

int main(int argc, char **argv)
{
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    GryFlux::NodeRegistry registry;
    registerExampleNodes(registry);
#ifdef GRYFLUX_WITH_OPENCV
    registerImageExampleNodes(registry);
    registerCustomImageNodes(registry);
#endif

    ApiRuntimeHandlers runtime;
    CompiledGraphCache compiledGraphCache;
    runtime.registry = &registry;
    runtime.compiledGraphCache = &compiledGraphCache;
    runtime.runPipeline = [&registry](const std::string &graphJson) {
        return runApiPipelineJson(registry, graphJson);
    };

    const int port = parsePort(argc, argv);
    const int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0)
    {
        std::cerr << "socket failed: " << std::strerror(errno) << std::endl;
        return 1;
    }

    int reuse = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(serverFd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0)
    {
        std::cerr << "bind failed: " << std::strerror(errno) << std::endl;
        close(serverFd);
        return 1;
    }

    if (listen(serverFd, 16) < 0)
    {
        std::cerr << "listen failed: " << std::strerror(errno) << std::endl;
        close(serverFd);
        return 1;
    }

    std::cout << "GryFluxUI listening on http://127.0.0.1:" << port << std::endl;

    while (g_running)
    {
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(serverFd, &readSet);
        timeval timeout{};
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        const int ready = select(serverFd + 1, &readSet, nullptr, nullptr, &timeout);
        if (ready < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            std::cerr << "select failed: " << std::strerror(errno) << std::endl;
            break;
        }
        if (ready == 0)
        {
            continue;
        }

        sockaddr_in clientAddress{};
        socklen_t clientLength = sizeof(clientAddress);
        const int clientFd = accept(serverFd, reinterpret_cast<sockaddr *>(&clientAddress), &clientLength);
        if (clientFd < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            std::cerr << "accept failed: " << std::strerror(errno) << std::endl;
            break;
        }

        handleClient(clientFd, runtime);
        close(clientFd);
    }

    close(serverFd);
    return 0;
}
