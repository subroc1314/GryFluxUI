#include "register_library.h"

#include "framework/node_library_registry.h"
#include "register_nodes.h"
#include "runtime/vision_pipeline_runtime.h"
#include "runtime/vision_preview.h"

void registerVisionNodeLibrary(GryFlux::NodeLibraryRegistry &library)
{
    registerVisionNodes(library.nodes());
    library.addCapability("opencv", "OpenCV");

    library.addPipelineRunner(
        "vision.source",
        100,
        GryFluxVision::isVisionGraph,
        [](const GryFlux::NodeRegistry &nodes,
           const GryFlux::ContextRegistry &contexts,
           const GryFlux::CompiledGraph &graph,
           std::size_t packetCount) {
            return GryFluxVision::runResultToJson(
                GryFluxVision::runFromCompiled(nodes, contexts, graph, packetCount));
        });
    library.addPreviewResolver("vision.files", 100, GryFluxVision::resolvePreview);
}
