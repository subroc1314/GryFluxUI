#include "tracking_preview.h"

namespace GryFluxTracking
{

bool resolvePreview(const GryFlux::GraphConfig &graph, GryFlux::NodeLibraryPreview &preview)
{
    const GryFlux::ConfigNode *input = nullptr;
    const GryFlux::ConfigNode *output = nullptr;
    for (const auto &node : graph.nodes)
    {
        if (node.role == GryFlux::ConfigNodeRole::Input) input = &node;
        if (node.role == GryFlux::ConfigNodeRole::Output) output = &node;
    }
    if (!input || !output || input->type != "source.VideoFile.Input" ||
        output->type != "output.DeepSORTVideo.Output")
    {
        return false;
    }

    preview.input.nodeId = input->id;
    preview.input.path = input->params.getOr<std::string>("path", "data/deepsort_dataset/crossroad.mp4");
    preview.input.kind = GryFlux::NodeLibraryPreviewKind::Video;
    preview.output.nodeId = output->id;
    preview.output.path = output->params.getOr<std::string>("path", "output/yolox_deepsort.mp4");
    preview.output.kind = GryFlux::NodeLibraryPreviewKind::Video;
    return true;
}

} // namespace GryFluxTracking
