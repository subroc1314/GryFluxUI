#include "runtime/vision_preview.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <vector>

namespace GryFluxVision
{
namespace
{

std::string lower(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

bool isImage(const std::filesystem::path &path)
{
    const auto extension = lower(path.extension().string());
    return extension == ".jpg" || extension == ".jpeg" || extension == ".png" || extension == ".bmp";
}

std::filesystem::path firstImage(const std::filesystem::path &directory)
{
    if (!std::filesystem::is_directory(directory)) return {};

    std::vector<std::filesystem::path> images;
    for (const auto &entry : std::filesystem::directory_iterator(directory))
    {
        if (entry.is_regular_file() && isImage(entry.path())) images.push_back(entry.path());
    }
    std::sort(images.begin(), images.end());
    return images.empty() ? std::filesystem::path{} : images.front();
}

} // namespace

bool resolvePreview(const GryFlux::GraphConfig &graph, GryFlux::NodeLibraryPreview &preview)
{
    const GryFlux::ConfigNode *input = nullptr;
    const GryFlux::ConfigNode *output = nullptr;
    for (const auto &node : graph.nodes)
    {
        if (node.role == GryFlux::ConfigNodeRole::Input) input = &node;
        if (node.role == GryFlux::ConfigNodeRole::Output) output = &node;
    }
    if (!input || !output) return false;

    if (input->type == "source.ImageDirectory.Input")
    {
        preview.input.nodeId = input->id;
        preview.input.path = firstImage(input->params.getOr<std::string>("directory", "data/dataset")).string();
        preview.input.kind = GryFlux::NodeLibraryPreviewKind::Image;
    }
    else
    {
        return false;
    }

    const auto stem = std::filesystem::path(preview.input.path).stem().string();
    preview.output.nodeId = output->id;
    if (output->type == "output.DetectionDirectory.Output")
    {
        const auto directory = output->params.getOr<std::string>("directory", "output");
        preview.output.path = (std::filesystem::path(directory) / "images" / (stem + ".jpg")).string();
    }
    else if (output->type == "output.SegmentationDirectory.Output")
    {
        const auto directory = output->params.getOr<std::string>("directory", "output");
        preview.output.path = (std::filesystem::path(directory) / "overlay" / (stem + ".jpg")).string();
    }
    return true;
}

} // namespace GryFluxVision
