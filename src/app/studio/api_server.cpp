/*************************************************************************************************************************
 * GryFluxUI - 接口服务
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 为界面集成提供轻量控制面网络接口：
 * - GET  /api/health
 * - GET  /api/preview/file/<path>
 * - GET  /api/preview/frame/<path>
 * - POST /api/preview/resolve
 * - GET  /api/nodes
 * - GET  /api/contexts
 * - GET  /api/graphs
 * - GET  /api/graphs/compiled
 * - GET  /api/graphs/load/<name>
 * - GET  /api/profiler/snapshots
 * - GET  /api/profiler/snapshots/<id>
 * - GET  /api/profiler/settings
 * - POST /api/profiler/enable|disable
 * - DELETE /api/profiler/snapshots[/<id>]
 * - POST /api/graphs/validate
 * - POST /api/graphs/compile
 * - POST /api/graphs/compiled/clear
 * - POST /api/graphs/save/<name>
 * - POST /api/pipeline/run
 * - POST /api/pipeline/run/<graph_id>
 *************************************************************************************************************************/

#include "framework/context_registry.h"
#include "framework/graph_compiler.h"
#include "framework/graph_config_loader.h"
#include "framework/node_descriptor_json.h"
#include "framework/node_registry.h"
#include "framework/profiler/profiling.h"
#include "example_pipeline_runtime.h"
#include "register_example_nodes.h"
#include "context/register_example_contexts.h"
#include "slot_pipeline_runtime.h"

#ifdef GRYFLUX_HAS_OPENCV
#include "image/custom_image_nodes.h"
#include "image/image_example_nodes.h"
#include "register_capability_nodes.h"
#include "runtime/vision_pipeline_runtime.h"
#endif
#if GRYFLUX_HAS_RKNN
#include "inference/rknn/register_rknn_context.h"
#include "inference/rknn/register_rknn_node.h"
#endif
#if defined(GRYFLUX_HAS_TRACKING) && GRYFLUX_HAS_TRACKING
#include <opencv2/imgcodecs.hpp>
#include <opencv2/videoio.hpp>
#endif

#include <algorithm>
#include <arpa/inet.h>
#include <chrono>
#include <cerrno>
#include <cctype>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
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

#ifdef GRYFLUX_HAS_OPENCV
constexpr bool kOpenCvAvailable = true;
#else
constexpr bool kOpenCvAvailable = false;
#endif
#if GRYFLUX_HAS_RKNN
constexpr bool kRknnAvailable = true;
#else
constexpr bool kRknnAvailable = false;
#endif
#ifndef GRYFLUX_ENABLE_UI
#define GRYFLUX_ENABLE_UI 1
#endif
constexpr bool kStudioUiEnabled = GRYFLUX_ENABLE_UI != 0;
constexpr bool kProfilingAvailable = GryFlux::Profiling::kBuildProfiling;

volatile std::sig_atomic_t g_running = 1;
const char *kSavedGraphDir = "graph_configs";
const char *kExampleGraphDir = "src/app/example/config";
const char *kProfilerSnapshotDir = "profiler_snapshots";
constexpr size_t kMaxCompiledGraphs = 32;
constexpr size_t kMaxProfilerSnapshots = 20;
constexpr uint64_t kMaxProfilerSnapshotBytes = 100ULL * 1024ULL * 1024ULL;
constexpr size_t kDefaultExamplePacketCount = 60;
constexpr size_t kDefaultSlotPacketCount = 64;

void handleSignal(int signalNumber)
{
    if (!g_running)
    {
        _exit(128 + signalNumber);
    }
    g_running = 0;
}

bool installSignalHandlers()
{
    struct sigaction action{};
    action.sa_handler = handleSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;

    return sigaction(SIGINT, &action, nullptr) == 0 &&
           sigaction(SIGTERM, &action, nullptr) == 0;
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
    const GryFlux::ContextRegistry *contextRegistry = nullptr;
    CompiledGraphCache *compiledGraphCache = nullptr;
    std::function<std::string(const std::string &graphJson)> runPipeline;
};

struct ProfilerSnapshot
{
    std::string id;
    std::string graphId;
    uint64_t createdAtNs = 0;
    uint64_t sizeBytes = 0;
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
    response << "Access-Control-Allow-Methods: GET, POST, DELETE, OPTIONS\r\n";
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

std::string readBinaryFile(const std::filesystem::path &path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
    {
        throw std::runtime_error("Failed to open preview file '" + path.string() + "'");
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

bool isPreviewImage(const std::filesystem::path &path)
{
    auto extension = lower(path.extension().string());
    return extension == ".jpg" || extension == ".jpeg" || extension == ".png" || extension == ".bmp";
}

bool isPreviewVideo(const std::filesystem::path &path)
{
    return lower(path.extension().string()) == ".mp4";
}

std::string previewContentType(const std::filesystem::path &path)
{
    const auto extension = lower(path.extension().string());
    if (extension == ".png") return "image/png";
    if (extension == ".bmp") return "image/bmp";
    if (extension == ".mp4") return "video/mp4";
    return "image/jpeg";
}

std::string percentEncode(const std::string &value)
{
    static constexpr char hex[] = "0123456789ABCDEF";
    std::ostringstream encoded;
    for (const unsigned char ch : value)
    {
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' || ch == '~')
        {
            encoded << static_cast<char>(ch);
        }
        else
        {
            encoded << '%' << hex[ch >> 4] << hex[ch & 0x0F];
        }
    }
    return encoded.str();
}

std::filesystem::path previewPathFromUrl(const std::string &rawPath)
{
    const auto requested = std::filesystem::path(urlDecode(rawPath));
    const auto root = std::filesystem::weakly_canonical(std::filesystem::current_path());
    const auto candidate = std::filesystem::weakly_canonical(
        requested.is_absolute() ? requested : root / requested);
    const auto rootText = root.generic_string();
    const auto candidateText = candidate.generic_string();
    if (candidateText != rootText && candidateText.rfind(rootText + "/", 0) != 0)
    {
        throw std::runtime_error("Preview file must be inside the project directory");
    }
    if (!std::filesystem::is_regular_file(candidate) ||
        (!isPreviewImage(candidate) && !isPreviewVideo(candidate)))
    {
        throw std::runtime_error("Preview image does not exist: " + requested.string());
    }
    return candidate;
}

void sendPreviewFile(int clientFd, const std::string &rawPath)
{
    const auto path = previewPathFromUrl(rawPath);
    sendResponse(clientFd, 200, "OK", readBinaryFile(path), previewContentType(path));
}

#if defined(GRYFLUX_HAS_TRACKING) && GRYFLUX_HAS_TRACKING
void sendPreviewFrame(int clientFd, const std::string &rawPath)
{
    const auto path = previewPathFromUrl(rawPath);
    if (!isPreviewVideo(path))
    {
        throw std::runtime_error("预览首帧接口只支持 MP4 文件");
    }
    cv::VideoCapture capture(path.string());
    cv::Mat frame;
    if (!capture.isOpened())
    {
        throw std::runtime_error("无法打开预览视频: " + path.string());
    }
    capture >> frame;
    if (frame.empty())
    {
        throw std::runtime_error("无法读取视频首帧: " + path.string());
    }
    std::vector<std::uint8_t> encoded;
    if (!cv::imencode(".jpg", frame, encoded))
    {
        throw std::runtime_error("无法编码视频首帧: " + path.string());
    }
    sendResponse(clientFd,
                 200,
                 "OK",
                 std::string(reinterpret_cast<const char *>(encoded.data()), encoded.size()),
                 "image/jpeg");
}
#endif

std::string previewUrl(const std::filesystem::path &path)
{
    return "/api/preview/file/" + percentEncode(path.generic_string());
}

std::string previewFrameUrl(const std::filesystem::path &path)
{
    return "/api/preview/frame/" + percentEncode(path.generic_string());
}

std::filesystem::path firstImageInDirectory(const std::filesystem::path &directory)
{
    if (!std::filesystem::is_directory(directory))
    {
        return {};
    }
    std::vector<std::filesystem::path> images;
    for (const auto &entry : std::filesystem::directory_iterator(directory))
    {
        if (entry.is_regular_file() && isPreviewImage(entry.path()))
        {
            images.push_back(entry.path());
        }
    }
    std::sort(images.begin(), images.end());
    return images.empty() ? std::filesystem::path{} : images.front();
}

std::string previewInfoJson(const std::string &body)
{
    const auto config = GryFlux::GraphConfigLoader::loadJsonString(body);
    const GryFlux::ConfigNode *input = nullptr;
    const GryFlux::ConfigNode *output = nullptr;
    for (const auto &node : config.nodes)
    {
        if (node.role == GryFlux::ConfigNodeRole::Input) input = &node;
        if (node.role == GryFlux::ConfigNodeRole::Output) output = &node;
    }

    std::ostringstream result;
    result << "{\"ok\": true, \"supported\": false, \"input\": null, \"output\": null}";
    if (!input || !output ||
        (input->type != "source.ImageDirectory.Input" && input->type != "source.VideoFile.Input"))
    {
        return result.str();
    }

    const bool videoPreview = input->type == "source.VideoFile.Input";
    const auto inputPath = videoPreview
                               ? std::filesystem::path(input->params.getOr<std::string>(
                                     "path", "data/deepsort_dataset/crossroad.mp4"))
                               : firstImageInDirectory(input->params.getOr<std::string>(
                                     "directory", "data/dataset"));
    if (inputPath.empty() || !std::filesystem::is_regular_file(inputPath))
    {
        return "{\"ok\": true, \"supported\": true, \"input\": null, \"output\": null}";
    }

    const auto stem = inputPath.stem().string();
    std::filesystem::path outputPath;
    if (output->type == "output.DetectionDirectory.Output")
    {
        const auto outputDirectory = output->params.getOr<std::string>("directory", "output");
        outputPath = std::filesystem::path(outputDirectory) / "images" / (stem + ".jpg");
    }
    else if (output->type == "output.SegmentationDirectory.Output")
    {
        const auto outputDirectory = output->params.getOr<std::string>("directory", "output");
        outputPath = std::filesystem::path(outputDirectory) / "overlay" / (stem + ".jpg");
    }
    else if (output->type == "output.DeepSORTVideo.Output")
    {
        outputPath = output->params.getOr<std::string>("path", "output/yolox_deepsort.mp4");
    }

    result.str("");
    result.clear();
    result << "{\"ok\": true, \"supported\": true, \"input\": {\"name\": \""
           << jsonEscape(inputPath.filename().string()) << "\", \"url\": \""
           << jsonEscape(previewUrl(inputPath)) << "\", \"kind\": \""
           << (videoPreview ? "video" : "image");
    if (videoPreview)
    {
        result << "\", \"poster_url\": \"" << jsonEscape(previewFrameUrl(inputPath));
    }
    result << "\"}, \"output\": ";
    if (outputPath.empty())
    {
        result << "null";
    }
    else
    {
        result << "{\"name\": \"" << jsonEscape(outputPath.filename().string())
               << "\", \"url\": \"" << jsonEscape(previewUrl(outputPath))
               << "\", \"kind\": \"" << (isPreviewVideo(outputPath) ? "video" : "image");
        if (isPreviewVideo(outputPath))
        {
            result << "\", \"poster_url\": \"" << jsonEscape(previewFrameUrl(outputPath));
        }
        result << "\", \"available\": "
               << (std::filesystem::is_regular_file(outputPath) ? "true" : "false") << "}";
    }
    result << "}";
    return result.str();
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

void appendGraphListEntry(std::ostringstream &out,
                          bool &first,
                          const std::string &source,
                          const std::string &name,
                          const std::string &requiredCapability = {},
                          bool available = true)
{
    if (!first)
    {
        out << ", ";
    }
    first = false;
    out << "{\"name\": \"" << jsonEscape(name) << "\", \"source\": \"" << jsonEscape(source) << "\"";
    if (!requiredCapability.empty())
    {
        out << ", \"requires\": \"" << jsonEscape(requiredCapability) << "\"";
    }
    if (!requiredCapability.empty() || !available)
    {
        out << ", \"available\": " << (available ? "true" : "false");
    }
    out << "}";
}

std::vector<std::string> listGraphFiles(const std::string &directory)
{
    std::vector<std::string> names;
    DIR *dir = opendir(directory.c_str());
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

std::string requiredGraphCapability(const GryFlux::GraphConfig &config)
{
    for (const auto &node : config.nodes)
    {
        if (node.type == "inference.RKNN") return "rknn";
    }
    for (const auto &node : config.nodes)
    {
        if (node.type.rfind("image.", 0) == 0 || node.type.rfind("custom.", 0) == 0 ||
            node.type.rfind("source.", 0) == 0 || node.type.rfind("preprocess.", 0) == 0 ||
            node.type.rfind("postprocess.", 0) == 0 || node.type.rfind("output.", 0) == 0)
        {
            return "opencv";
        }
    }
    return {};
}

void appendConfiguredGraph(std::ostringstream &out,
                           bool &first,
                           const ApiRuntimeHandlers &runtime,
                           const std::string &source,
                           const std::string &name,
                           const std::string &path)
{
    std::string capability;
    bool available = false;
    try
    {
        const auto config = GryFlux::GraphConfigLoader::loadJsonFile(path);
        capability = requiredGraphCapability(config);
        available = true;
        for (const auto &node : config.nodes)
        {
            if (!runtime.registry->contains(node.type))
            {
                available = false;
                break;
            }
            const auto &descriptor = runtime.registry->descriptor(node.type);
            if (descriptor.contextContract.empty()) continue;

            const auto contextType = node.contextType.empty()
                                         ? runtime.contextRegistry->defaultForContract(descriptor.contextContract)
                                         : node.contextType;
            if (contextType.empty() || !runtime.contextRegistry->contains(contextType) ||
                runtime.contextRegistry->descriptor(contextType).contract != descriptor.contextContract)
            {
                available = false;
                break;
            }
        }
    }
    catch (const std::exception &)
    {
    }
    appendGraphListEntry(out, first, source, name, capability, available);
}

std::string listGraphsJson(const ApiRuntimeHandlers &runtime)
{
    std::ostringstream out;
    out << "{\"graphs\": [";
    bool first = true;
    for (const auto &name : listGraphFiles(kExampleGraphDir))
    {
        appendConfiguredGraph(out, first, runtime, "example", name, exampleGraphPath(name));
    }
    for (const auto &name : listGraphFiles(kSavedGraphDir))
    {
        appendConfiguredGraph(out, first, runtime, "saved", name, savedGraphPath(name));
    }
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
    GryFlux::GraphCompiler compiler(*runtime.registry, *runtime.contextRegistry);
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
    out << "runtime:" << config.runtime.threadPoolSize << "|" << config.runtime.maxActivePackets << "\n";
    out << "nodes:";
    for (const auto &node : config.nodes)
    {
        out << node.id << "|" << node.type << "|" << configRoleToString(node.role)
            << "|context:" << node.contextType << "|params:";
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

std::string sanitizeProfilerSnapshotId(std::string id)
{
    id = urlDecode(std::move(id));
    if (id.size() > 5 && id.substr(id.size() - 5) == ".json")
    {
        id.resize(id.size() - 5);
    }
    if (id.empty() || id.size() > 160 || id.rfind("timeline_", 0) != 0)
    {
        throw std::runtime_error("Invalid profiler snapshot id");
    }
    for (const char ch : id)
    {
        if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '_' && ch != '-')
        {
            throw std::runtime_error("Invalid profiler snapshot id");
        }
    }
    return id;
}

std::string profilerSnapshotPath(const std::string &id)
{
    return std::string(kProfilerSnapshotDir) + "/" + id + ".json";
}

ProfilerSnapshot profilerSnapshotFromFile(const std::string &id, const struct stat &info)
{
    ProfilerSnapshot snapshot;
    snapshot.id = id;
    snapshot.sizeBytes = static_cast<uint64_t>(info.st_size);

    constexpr size_t prefixSize = sizeof("timeline_") - 1;
    const auto graphStart = id.find("_g_", prefixSize);
    if (graphStart != std::string::npos)
    {
        try
        {
            snapshot.createdAtNs = std::stoull(id.substr(prefixSize, graphStart - prefixSize));
        }
        catch (const std::exception &)
        {
            snapshot.createdAtNs = 0;
        }
        snapshot.graphId = id.substr(graphStart + 1);
    }
    return snapshot;
}

std::vector<ProfilerSnapshot> listProfilerSnapshots()
{
    std::vector<ProfilerSnapshot> snapshots;
    DIR *dir = opendir(kProfilerSnapshotDir);
    if (!dir)
    {
        return snapshots;
    }

    while (auto *entry = readdir(dir))
    {
        const std::string fileName = entry->d_name;
        if (fileName.size() <= 5 || fileName.substr(fileName.size() - 5) != ".json")
        {
            continue;
        }

        try
        {
            const auto id = sanitizeProfilerSnapshotId(fileName);
            struct stat info
            {
            };
            if (lstat(profilerSnapshotPath(id).c_str(), &info) == 0 && S_ISREG(info.st_mode))
            {
                snapshots.push_back(profilerSnapshotFromFile(id, info));
            }
        }
        catch (const std::exception &)
        {
        }
    }
    closedir(dir);

    std::sort(snapshots.begin(), snapshots.end(), [](const ProfilerSnapshot &a, const ProfilerSnapshot &b) {
        if (a.createdAtNs != b.createdAtNs)
        {
            return a.createdAtNs > b.createdAtNs;
        }
        return a.id > b.id;
    });
    return snapshots;
}

std::string profilerSnapshotMetadataJson(const ProfilerSnapshot &snapshot)
{
    std::ostringstream out;
    out << "{";
    out << "\"id\": \"" << jsonEscape(snapshot.id) << "\", ";
    out << "\"graph_id\": \"" << jsonEscape(snapshot.graphId) << "\", ";
    out << "\"created_at_ns\": " << snapshot.createdAtNs << ", ";
    out << "\"size_bytes\": " << snapshot.sizeBytes << ", ";
    out << "\"data_url\": \"/api/profiler/snapshots/" << jsonEscape(snapshot.id) << "\", ";
    out << "\"viewer_url\": \"/profiler?snapshot=" << jsonEscape(snapshot.id) << "\"";
    out << "}";
    return out.str();
}

std::string readProfilerSnapshotJson(const std::string &rawId)
{
    const auto id = sanitizeProfilerSnapshotId(rawId);
    struct stat info
    {
    };
    const auto path = profilerSnapshotPath(id);
    if (lstat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
    {
        throw std::runtime_error("Profiler snapshot '" + id + "' not found");
    }
    return readTextFile(path);
}

std::string profilerSnapshotsJson()
{
    const auto snapshots = listProfilerSnapshots();
    uint64_t totalBytes = 0;
    for (const auto &snapshot : snapshots)
    {
        totalBytes += snapshot.sizeBytes;
    }

    std::ostringstream out;
    out << "{\"ok\": true, ";
    out << "\"max_snapshots\": " << kMaxProfilerSnapshots << ", ";
    out << "\"max_total_bytes\": " << kMaxProfilerSnapshotBytes << ", ";
    out << "\"total_bytes\": " << totalBytes << ", ";
    out << "\"snapshots\": [";
    for (size_t i = 0; i < snapshots.size(); ++i)
    {
        if (i > 0)
        {
            out << ", ";
        }
        out << profilerSnapshotMetadataJson(snapshots[i]);
    }
    out << "]}";
    return out.str();
}

void pruneProfilerSnapshots()
{
    auto snapshots = listProfilerSnapshots();
    uint64_t totalBytes = 0;
    for (const auto &snapshot : snapshots)
    {
        totalBytes += snapshot.sizeBytes;
    }

    while (snapshots.size() > 1 &&
           (snapshots.size() > kMaxProfilerSnapshots || totalBytes > kMaxProfilerSnapshotBytes))
    {
        const auto oldest = snapshots.back();
        if (unlink(profilerSnapshotPath(oldest.id).c_str()) != 0 && errno != ENOENT)
        {
            throw std::runtime_error("Failed to prune profiler snapshot '" + oldest.id + "': " + std::strerror(errno));
        }
        totalBytes = totalBytes > oldest.sizeBytes ? totalBytes - oldest.sizeBytes : 0;
        snapshots.pop_back();
    }
}

ProfilerSnapshot saveProfilerSnapshot(const std::string &graphId)
{
    if (GryFlux::Profiling::snapshotEvents().empty())
    {
        throw std::runtime_error("Profiler captured no events for this run");
    }

    ensureDirectory(kProfilerSnapshotDir);
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto createdAtNs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
    const auto id = sanitizeProfilerSnapshotId("timeline_" + std::to_string(createdAtNs) + "_" + graphId);
    const auto path = profilerSnapshotPath(id);
    const auto temporaryPath = path + ".tmp";

    if (!GryFlux::Profiling::dumpTimelineJson(temporaryPath) || !fileExists(temporaryPath))
    {
        unlink(temporaryPath.c_str());
        throw std::runtime_error("Failed to write profiler snapshot");
    }
    if (rename(temporaryPath.c_str(), path.c_str()) != 0)
    {
        const std::string error = std::strerror(errno);
        unlink(temporaryPath.c_str());
        throw std::runtime_error("Failed to finalize profiler snapshot: " + error);
    }

    pruneProfilerSnapshots();
    struct stat info
    {
    };
    if (lstat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
    {
        throw std::runtime_error("Profiler snapshot disappeared after writing");
    }
    return profilerSnapshotFromFile(id, info);
}

std::string saveProfilerSnapshotToPath(const std::string &outputPath, const std::string &graphId)
{
    if (GryFlux::Profiling::snapshotEvents().empty())
    {
        throw std::runtime_error("Profiler captured no events for this run");
    }

    const std::filesystem::path path(outputPath);
    if (path.empty() || path.filename().empty())
    {
        throw std::runtime_error("Profiler output must be a file path");
    }
    if (path.has_parent_path())
    {
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        if (error)
        {
            throw std::runtime_error("Failed to create profiler output directory: " + error.message());
        }
    }

    const auto temporaryPath = outputPath + ".tmp";
    if (!GryFlux::Profiling::dumpTimelineJson(temporaryPath) || !fileExists(temporaryPath))
    {
        unlink(temporaryPath.c_str());
        throw std::runtime_error("Failed to write profiler output '" + outputPath + "'");
    }
    if (rename(temporaryPath.c_str(), outputPath.c_str()) != 0)
    {
        const std::string error = std::strerror(errno);
        unlink(temporaryPath.c_str());
        throw std::runtime_error("Failed to finalize profiler output: " + error);
    }

    struct stat info
    {
    };
    if (lstat(outputPath.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
    {
        throw std::runtime_error("Profiler output disappeared after writing");
    }

    std::ostringstream out;
    out << "{";
    out << "\"graph_id\": \"" << jsonEscape(graphId) << "\", ";
    out << "\"path\": \"" << jsonEscape(outputPath) << "\", ";
    out << "\"size_bytes\": " << static_cast<uint64_t>(info.st_size);
    out << "}";
    return out.str();
}

std::string attachProfilerSnapshot(std::string runJson,
                                   const std::string &graphId,
                                   const std::string &profileOutput = {})
{
    const auto closingBrace = runJson.find_last_of('}');
    if (closingBrace == std::string::npos)
    {
        throw std::runtime_error("Pipeline returned malformed JSON");
    }

    std::string field = ", \"profiling_enabled\": false, \"profiler_snapshot\": null";
    if (GryFlux::Profiling::isEnabled())
    {
        if (!profileOutput.empty())
        {
            field = ", \"profiling_enabled\": true, \"profiler_snapshot\": " +
                    saveProfilerSnapshotToPath(profileOutput, graphId);
            runJson.insert(closingBrace, field);
            return runJson;
        }
        try
        {
            field = ", \"profiling_enabled\": true, \"profiler_snapshot\": " +
                    profilerSnapshotMetadataJson(saveProfilerSnapshot(graphId));
        }
        catch (const std::exception &e)
        {
            field = ", \"profiling_enabled\": true, \"profiler_snapshot\": null, \"profiler_error\": \"" +
                    jsonEscape(e.what()) + "\"";
        }
    }
    runJson.insert(closingBrace, field);
    return runJson;
}

std::string profilerSettingsJson()
{
    std::ostringstream out;
    out << "{\"ok\": true, ";
    out << "\"available\": " << (kProfilingAvailable ? "true" : "false") << ", ";
    out << "\"enabled\": " << (GryFlux::Profiling::isEnabled() ? "true" : "false");
    out << "}";
    return out.str();
}

std::string setProfilerEnabledJson(bool enabled)
{
    if (enabled && !kProfilingAvailable)
    {
        throw std::runtime_error("Profiling support was not compiled into this build");
    }
    GryFlux::Profiling::setEnabled(false);
    GryFlux::Profiling::reset();
    if (enabled)
    {
        GryFlux::Profiling::setEnabled(true);
    }
    return profilerSettingsJson();
}

std::string deleteProfilerSnapshot(const std::string &rawId)
{
    const auto id = sanitizeProfilerSnapshotId(rawId);
    if (unlink(profilerSnapshotPath(id).c_str()) != 0)
    {
        if (errno == ENOENT)
        {
            throw std::runtime_error("Profiler snapshot '" + id + "' not found");
        }
        throw std::runtime_error("Failed to delete profiler snapshot '" + id + "': " + std::strerror(errno));
    }
    return "{\"ok\": true, \"deleted\": \"" + jsonEscape(id) + "\"}";
}

std::string clearProfilerSnapshots()
{
    const auto snapshots = listProfilerSnapshots();
    size_t deleted = 0;
    for (const auto &snapshot : snapshots)
    {
        if (unlink(profilerSnapshotPath(snapshot.id).c_str()) == 0 || errno == ENOENT)
        {
            deleted++;
        }
        else
        {
            throw std::runtime_error("Failed to delete profiler snapshot '" + snapshot.id + "': " + std::strerror(errno));
        }
    }
    return "{\"ok\": true, \"deleted\": " + std::to_string(deleted) + "}";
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

void sendProfilerUi(int clientFd)
{
    sendResponse(clientFd,
                 200,
                 "OK",
                 readTextFile("src/app/studio/ui/profiler.html"),
                 "text/html; charset=utf-8");
}

std::string validateGraphJson(const ApiRuntimeHandlers &runtime, const std::string &body)
{
    GryFlux::GraphCompiler compiler(*runtime.registry, *runtime.contextRegistry);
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

std::string runCompiledPipelineJson(const GryFlux::NodeRegistry &registry,
                                    const GryFlux::ContextRegistry &contextRegistry,
                                    const GryFlux::CompiledGraph &compiled,
                                    const std::string &graphId,
                                    size_t packetCount = 0,
                                    const std::string &profileOutput = {});

std::string runPipelineJson(const GryFlux::NodeRegistry &registry,
                            const GryFlux::ContextRegistry &contextRegistry,
                            const std::string &body,
                            size_t packetCount = 0,
                            const std::string &profileOutput = {})
{
    const auto config = GryFlux::GraphConfigLoader::loadJsonString(body);
    GryFlux::GraphCompiler compiler(registry, contextRegistry);
    auto compiled = compiler.compile(config);
    return runCompiledPipelineJson(registry,
                                   contextRegistry,
                                   compiled,
                                   graphIdForCanonicalConfig(config),
                                   packetCount,
                                   profileOutput);
}

std::string runCompiledPipelineJson(const GryFlux::NodeRegistry &registry,
                                    const GryFlux::ContextRegistry &contextRegistry,
                                    const GryFlux::CompiledGraph &compiled,
                                    const std::string &graphId,
                                    size_t packetCount,
                                    const std::string &profileOutput)
{
    GryFlux::Profiling::reset();
    std::string resultJson;

#ifdef GRYFLUX_HAS_OPENCV
    if (GryFluxVision::isVisionGraph(compiled))
    {
        resultJson = GryFluxVision::runResultToJson(
            GryFluxVision::runFromCompiled(registry, contextRegistry, compiled, packetCount));
    }
    else
#endif
    if (hasTypedSlots(compiled.slotCounts))
    {
        resultJson = slotPipelineRunResultToJson(
            runSlotPipelineFromCompiled(registry,
                                        contextRegistry,
                                        compiled,
                                        packetCount == 0 ? kDefaultSlotPacketCount : packetCount));
    }
    else
    {
        resultJson = examplePipelineRunResultToJson(
            runExamplePipelineFromCompiled(registry,
                                           contextRegistry,
                                           compiled,
                                           packetCount == 0 ? kDefaultExamplePacketCount : packetCount));
    }
    return attachProfilerSnapshot(std::move(resultJson), graphId, profileOutput);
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

    GryFlux::GraphCompiler compiler(*runtime.registry, *runtime.contextRegistry);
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
    return runCompiledPipelineJson(*runtime.registry, *runtime.contextRegistry, it->second.compiled, graphId);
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
        if (!runtime.registry || !runtime.contextRegistry)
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
            sendResponse(clientFd,
                         200,
                         "OK",
                         std::string("{\"ok\": true, \"capabilities\": {\"opencv\": ") +
                             (kOpenCvAvailable ? "true" : "false") + ", \"profiling\": " +
                             (kProfilingAvailable ? "true" : "false") +
                             ", \"rknn\": " + (kRknnAvailable ? "true" : "false") +
                             "}, \"profiler\": {\"enabled\": " +
                             (GryFlux::Profiling::isEnabled() ? "true" : "false") + "}}");
        }
        else if (request.method == "GET" && request.path.rfind("/api/preview/file/", 0) == 0)
        {
            try
            {
                sendPreviewFile(clientFd,
                                request.path.substr(std::string("/api/preview/file/").size()));
            }
            catch (const std::exception &e)
            {
                sendResponse(clientFd,
                             404,
                             "Not Found",
                             "{\"ok\": false, \"error\": \"" + jsonEscape(e.what()) + "\"}");
            }
        }
#if defined(GRYFLUX_HAS_TRACKING) && GRYFLUX_HAS_TRACKING
        else if (request.method == "GET" && request.path.rfind("/api/preview/frame/", 0) == 0)
        {
            try
            {
                sendPreviewFrame(clientFd,
                                 request.path.substr(std::string("/api/preview/frame/").size()));
            }
            catch (const std::exception &e)
            {
                sendResponse(clientFd,
                             404,
                             "Not Found",
                             "{\"ok\": false, \"error\": \"" + jsonEscape(e.what()) + "\"}");
            }
        }
#endif
        else if (request.method == "POST" && request.path == "/api/preview/resolve")
        {
            try
            {
                sendResponse(clientFd, 200, "OK", previewInfoJson(request.body));
            }
            catch (const GryFlux::GraphConfigException &e)
            {
                sendResponse(clientFd, 400, "Bad Request", graphConfigErrorToJson(e));
            }
            catch (const std::exception &e)
            {
                sendResponse(clientFd,
                             400,
                             "Bad Request",
                             "{\"ok\": false, \"error\": \"" + jsonEscape(e.what()) + "\"}");
            }
        }
        else if (request.method == "GET" &&
                 (request.path == "/profiler" || request.path == "/profiler/" ||
                  request.path == "/profiler.html" || request.path == "/ui/profiler.html"))
        {
            sendProfilerUi(clientFd);
        }
        else if (request.method == "GET" && request.path == "/api/profiler/snapshots")
        {
            sendResponse(clientFd, 200, "OK", profilerSnapshotsJson());
        }
        else if (request.method == "GET" && request.path == "/api/profiler/settings")
        {
            sendResponse(clientFd, 200, "OK", profilerSettingsJson());
        }
        else if (request.method == "POST" && request.path == "/api/profiler/enable")
        {
            sendResponse(clientFd, 200, "OK", setProfilerEnabledJson(true));
        }
        else if (request.method == "POST" && request.path == "/api/profiler/disable")
        {
            sendResponse(clientFd, 200, "OK", setProfilerEnabledJson(false));
        }
        else if (request.method == "GET" && request.path.rfind("/api/profiler/snapshots/", 0) == 0)
        {
            sendResponse(clientFd,
                         200,
                         "OK",
                         readProfilerSnapshotJson(
                             request.path.substr(std::string("/api/profiler/snapshots/").size())));
        }
        else if (request.method == "DELETE" && request.path == "/api/profiler/snapshots")
        {
            sendResponse(clientFd, 200, "OK", clearProfilerSnapshots());
        }
        else if (request.method == "DELETE" && request.path.rfind("/api/profiler/snapshots/", 0) == 0)
        {
            sendResponse(clientFd,
                         200,
                         "OK",
                         deleteProfilerSnapshot(
                             request.path.substr(std::string("/api/profiler/snapshots/").size())));
        }
        else if (request.method == "GET" && request.path == "/api/nodes")
        {
            sendResponse(clientFd, 200, "OK", GryFlux::nodeDescriptorsToJson(runtime.registry->listDescriptors()));
        }
        else if (request.method == "GET" && request.path == "/api/contexts")
        {
            sendResponse(clientFd,
                         200,
                         "OK",
                         GryFlux::contextDescriptorsToJson(runtime.contextRegistry->listDescriptors()));
        }
        else if (request.method == "GET" && request.path == "/api/graphs")
        {
            sendResponse(clientFd, 200, "OK", listGraphsJson(runtime));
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

struct CommandLineOptions
{
    int port = 18080;
    bool portSpecified = false;
    std::string graphPath;
    size_t packetCount = 0;
    bool packetCountSpecified = false;
    bool quiet = false;
    bool profile = false;
    std::string profileOutput;
    bool showHelp = false;
};

uint64_t parsePositiveInteger(const std::string &value, const std::string &option, uint64_t maximum)
{
    if (value.empty() || value.front() == '-')
    {
        throw std::runtime_error(option + " requires a positive integer");
    }
    size_t consumed = 0;
    uint64_t parsed = 0;
    try
    {
        parsed = std::stoull(value, &consumed);
    }
    catch (const std::exception &)
    {
        throw std::runtime_error(option + " requires a positive integer");
    }
    if (consumed != value.size() || parsed == 0 || parsed > maximum)
    {
        throw std::runtime_error(option + " is outside the supported range");
    }
    return parsed;
}

CommandLineOptions parseCommandLine(int argc, char **argv)
{
    CommandLineOptions options;

    for (int i = 1; i < argc; ++i)
    {
        const std::string argument = argv[i];
        auto requireValue = [&](const std::string &option) {
            if (i + 1 >= argc)
            {
                throw std::runtime_error(option + " requires a value");
            }
            return std::string(argv[++i]);
        };

        if (argument == "-h" || argument == "--help")
        {
            options.showHelp = true;
        }
        else if (argument == "--port")
        {
            options.port = static_cast<int>(parsePositiveInteger(requireValue(argument), argument, 65535));
            options.portSpecified = true;
        }
        else if (argument == "--graph")
        {
            if (!options.graphPath.empty())
            {
                throw std::runtime_error("Only one graph JSON may be specified");
            }
            options.graphPath = requireValue(argument);
        }
        else if (argument == "--packets")
        {
            options.packetCount = static_cast<size_t>(parsePositiveInteger(
                requireValue(argument),
                argument,
                static_cast<uint64_t>(std::numeric_limits<int>::max())));
            options.packetCountSpecified = true;
        }
        else if (argument == "--quiet")
        {
            options.quiet = true;
        }
        else if (argument == "--profile")
        {
            options.profile = true;
        }
        else if (argument == "--profile-output")
        {
            options.profileOutput = requireValue(argument);
            if (options.profileOutput.empty() || options.profileOutput == "-")
            {
                throw std::runtime_error("--profile-output requires a file path");
            }
        }
        else if (argument != "-" && !argument.empty() && argument.front() == '-')
        {
            throw std::runtime_error("Unknown option '" + argument + "'");
        }
        else
        {
            if (!options.graphPath.empty())
            {
                throw std::runtime_error("Only one graph JSON may be specified");
            }
            options.graphPath = argument;
        }
    }

    if (options.showHelp)
    {
        return options;
    }
    if (!kStudioUiEnabled && options.portSpecified)
    {
        throw std::runtime_error("--port is unavailable because this build has HTTP/UI mode disabled");
    }
    if (!options.graphPath.empty() && options.portSpecified)
    {
        throw std::runtime_error("--port cannot be used in headless graph mode");
    }
    if (!options.profileOutput.empty() && !options.profile)
    {
        throw std::runtime_error("--profile-output requires --profile");
    }
    if (options.profile && !kProfilingAvailable)
    {
        throw std::runtime_error("--profile is unavailable because profiling was compiled out");
    }
    if (options.graphPath.empty() &&
        (options.packetCountSpecified || options.quiet || options.profile || !options.profileOutput.empty()))
    {
        throw std::runtime_error("Headless run options require a graph JSON");
    }
    if (!kStudioUiEnabled && options.graphPath.empty())
    {
        throw std::runtime_error("This headless-only build requires a graph JSON");
    }
    return options;
}

void printUsage(std::ostream &out, const char *program)
{
    out << "Usage:\n";
    if (kStudioUiEnabled)
    {
        out << "  " << program << " [--port PORT]\n";
    }
    out << "  " << program << " GRAPH.json [--packets COUNT] [--quiet]";
    if (kProfilingAvailable)
    {
        out << " [--profile [--profile-output FILE]]";
    }
    out << "\n";
    out << "  " << program << " --graph GRAPH.json [--packets COUNT] [--quiet]";
    if (kProfilingAvailable)
    {
        out << " [--profile [--profile-output FILE]]";
    }
    out << "\n\n";
    out << "Modes:\n";
    if (kStudioUiEnabled)
    {
        out << "  No graph argument       Start the GryFlux Studio UI server.\n";
    }
    else
    {
        out << "  HTTP/UI mode            Disabled in this build.\n";
    }
    out << "  GRAPH.json / --graph    Compile and run the graph without starting the UI server.\n\n";
    out << "Options:\n";
    if (kStudioUiEnabled)
    {
        out << "  --port PORT             UI server port (default: 18080).\n";
    }
    out << "  --packets COUNT         Override the runtime packet count.\n";
    out << "  --quiet                 Disable framework logs; print only the result JSON to stdout.\n";
    if (kProfilingAvailable)
    {
        out << "  --profile               Capture a profiling timeline for this headless run.\n";
        out << "  --profile-output FILE   Write the timeline only to FILE (requires --profile).\n";
    }
    out << "  -h, --help              Show this help.\n";
    out << "  Use '-' as GRAPH.json to read the graph from standard input.\n";
}

std::string readGraphInput(const std::string &path)
{
    if (path != "-")
    {
        return readTextFile(path);
    }
    std::ostringstream input;
    input << std::cin.rdbuf();
    return input.str();
}

class ScopedConsoleSilencer
{
public:
    explicit ScopedConsoleSilencer(bool enabled)
        : enabled_(enabled)
    {
        if (enabled_)
        {
            stdoutBuffer_ = std::cout.rdbuf(discardedStdout_.rdbuf());
            stderrBuffer_ = std::cerr.rdbuf(discardedStderr_.rdbuf());
        }
    }

    ~ScopedConsoleSilencer()
    {
        restore();
    }

    void restore()
    {
        if (!enabled_)
        {
            return;
        }
        std::cout.rdbuf(stdoutBuffer_);
        std::cerr.rdbuf(stderrBuffer_);
        enabled_ = false;
    }

private:
    bool enabled_ = false;
    std::ostringstream discardedStdout_;
    std::ostringstream discardedStderr_;
    std::streambuf *stdoutBuffer_ = nullptr;
    std::streambuf *stderrBuffer_ = nullptr;
};

int runHeadless(const CommandLineOptions &options,
                const GryFlux::NodeRegistry &registry,
                const GryFlux::ContextRegistry &contextRegistry)
{
    ScopedConsoleSilencer consoleSilencer(options.quiet);
    try
    {
        GryFlux::Profiling::setEnabled(options.profile);
        const auto graphJson = readGraphInput(options.graphPath);
        const auto result = runPipelineJson(registry,
                                            contextRegistry,
                                            graphJson,
                                            options.packetCount,
                                            options.profileOutput);
        consoleSilencer.restore();
        std::cout << result << std::endl;
        return 0;
    }
    catch (const GryFlux::GraphCompileException &e)
    {
        consoleSilencer.restore();
        std::cerr << graphCompileErrorToJson(e) << std::endl;
    }
    catch (const GryFlux::GraphConfigException &e)
    {
        consoleSilencer.restore();
        std::cerr << graphConfigErrorToJson(e) << std::endl;
    }
    catch (const std::exception &e)
    {
        consoleSilencer.restore();
        std::cerr << "{\"ok\": false, \"code\": \"runtime.error\", \"error\": \""
                  << jsonEscape(e.what()) << "\"}" << std::endl;
    }
    return 3;
}

} // 匿名命名空间

int main(int argc, char **argv)
{
    CommandLineOptions options;
    try
    {
        options = parseCommandLine(argc, argv);
    }
    catch (const std::exception &e)
    {
        std::cerr << "Argument error: " << e.what() << "\n\n";
        printUsage(std::cerr, argv[0]);
        return 2;
    }
    if (options.showHelp)
    {
        printUsage(std::cout, argv[0]);
        return 0;
    }

    if (!installSignalHandlers())
    {
        std::cerr << "Failed to install signal handlers: " << std::strerror(errno) << std::endl;
        return 1;
    }
    GryFlux::Profiling::setEnabled(false);
    GryFlux::Profiling::reset();

    GryFlux::NodeRegistry registry;
    GryFlux::ContextRegistry contextRegistry;
    registerExampleNodes(registry);
    registerExampleContexts(contextRegistry);
#ifdef GRYFLUX_HAS_OPENCV
    registerImageExampleNodes(registry);
    registerCustomImageNodes(registry);
    registerCapabilityNodes(registry);
#endif
#if GRYFLUX_HAS_RKNN
    registerRknnInferenceNode(registry);
    registerRknnInferenceContext(contextRegistry);
#endif

    if (!options.graphPath.empty())
    {
        return runHeadless(options, registry, contextRegistry);
    }

    if (!kStudioUiEnabled)
    {
        std::cerr << "This build has HTTP/UI mode disabled; provide a graph JSON to run headlessly.\n";
        return 2;
    }

    ApiRuntimeHandlers runtime;
    CompiledGraphCache compiledGraphCache;
    runtime.registry = &registry;
    runtime.contextRegistry = &contextRegistry;
    runtime.compiledGraphCache = &compiledGraphCache;
    runtime.runPipeline = [&registry, &contextRegistry](const std::string &graphJson) {
        return runPipelineJson(registry, contextRegistry, graphJson);
    };

    const int port = options.port;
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
    std::cout << "GryFluxUI stopped." << std::endl;
    return 0;
}
