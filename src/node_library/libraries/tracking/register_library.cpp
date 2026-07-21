#include "register_library.h"

#include "framework/node_library_registry.h"
#include "register_nodes.h"
#include "tracking_pipeline_runtime.h"
#include "tracking_preview.h"

void registerTrackingNodeLibrary(GryFlux::NodeLibraryRegistry &library)
{
    registerTrackingNodes(library.nodes());
    library.addCapability("tracking", "Video tracking");
    library.addPipelineRunner(
        "tracking.video_source",
        110,
        GryFluxTracking::isTrackingGraph,
        [](const GryFlux::NodeRegistry &nodes,
           const GryFlux::ContextRegistry &contexts,
           const GryFlux::CompiledGraph &graph,
           std::size_t packetCount) {
            return GryFluxTracking::runResultToJson(
                GryFluxTracking::runFromCompiled(nodes, contexts, graph, packetCount));
        });
    library.addPreviewResolver("tracking.video", 110, GryFluxTracking::resolvePreview);
}
