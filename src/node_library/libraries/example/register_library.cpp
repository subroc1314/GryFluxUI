#include "register_library.h"

#include "context/register_example_contexts.h"
#include "example_pipeline_runtime.h"
#include "framework/node_library_registry.h"
#include "register_nodes.h"
#include "slot_pipeline_runtime.h"

namespace
{

bool hasTypedSlots(const GryFlux::CompiledGraph &graph)
{
    const auto &counts = graph.slotCounts;
    return counts.images > 0 || counts.tensors > 0 || counts.detections > 0 ||
           counts.tracks > 0 || counts.metadata > 0 || counts.scalars > 0;
}

} // namespace

void registerExampleNodeLibrary(GryFlux::NodeLibraryRegistry &library)
{
    registerExampleNodes(library.nodes());
    registerExampleContexts(library.contexts());

    library.addPipelineRunner(
        "example.slot_packet",
        0,
        hasTypedSlots,
        [](const GryFlux::NodeRegistry &nodes,
           const GryFlux::ContextRegistry &contexts,
           const GryFlux::CompiledGraph &graph,
           std::size_t packetCount) {
            return slotPipelineRunResultToJson(
                runSlotPipelineFromCompiled(nodes, contexts, graph, packetCount == 0 ? 64 : packetCount));
        });

    library.addPipelineRunner(
        "example.data_packet",
        -100,
        [](const GryFlux::CompiledGraph &) { return true; },
        [](const GryFlux::NodeRegistry &nodes,
           const GryFlux::ContextRegistry &contexts,
           const GryFlux::CompiledGraph &graph,
           std::size_t packetCount) {
            return examplePipelineRunResultToJson(
                runExamplePipelineFromCompiled(nodes, contexts, graph, packetCount == 0 ? 60 : packetCount));
        });
}
