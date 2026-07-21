#include "framework/node_library_registry.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace GryFlux
{

NodeLibraryRegistry::NodeLibraryRegistry(NodeRegistry &nodes, ContextRegistry &contexts)
    : nodes_(nodes), contexts_(contexts)
{
}

void NodeLibraryRegistry::addCapability(std::string id, std::string displayName)
{
    if (id.empty())
    {
        throw std::invalid_argument("Node library capability id must not be empty");
    }
    const auto duplicate = std::find_if(
        capabilities_.begin(), capabilities_.end(), [&id](const NodeLibraryCapability &capability) {
            return capability.id == id;
        });
    if (duplicate != capabilities_.end())
    {
        return;
    }
    capabilities_.push_back({std::move(id), std::move(displayName)});
}

void NodeLibraryRegistry::addPipelineRunner(std::string id,
                                            int priority,
                                            SupportsGraph supports,
                                            RunGraph run)
{
    if (id.empty() || !supports || !run)
    {
        throw std::invalid_argument("Node library pipeline runner requires id, predicate and callback");
    }
    const auto duplicate = std::find_if(
        runners_.begin(), runners_.end(), [&id](const PipelineRunner &runner) {
            return runner.id == id;
        });
    if (duplicate != runners_.end())
    {
        throw std::invalid_argument("Node library pipeline runner already registered: " + id);
    }

    runners_.push_back({std::move(id), priority, std::move(supports), std::move(run)});
    std::stable_sort(runners_.begin(), runners_.end(), [](const PipelineRunner &lhs, const PipelineRunner &rhs) {
        return lhs.priority > rhs.priority;
    });
}

std::string NodeLibraryRegistry::run(const CompiledGraph &graph, std::size_t packetCount) const
{
    for (const auto &runner : runners_)
    {
        if (runner.supports(graph))
        {
            return runner.run(nodes_, contexts_, graph, packetCount);
        }
    }
    throw std::runtime_error("No node library pipeline runner accepts the compiled graph");
}

void NodeLibraryRegistry::addPreviewResolver(std::string id,
                                             int priority,
                                             ResolvePreview resolve)
{
    if (id.empty() || !resolve)
    {
        throw std::invalid_argument("Node library preview resolver requires id and callback");
    }
    const auto duplicate = std::find_if(
        previewResolvers_.begin(), previewResolvers_.end(), [&id](const PreviewResolver &resolver) {
            return resolver.id == id;
        });
    if (duplicate != previewResolvers_.end())
    {
        throw std::invalid_argument("Node library preview resolver already registered: " + id);
    }

    previewResolvers_.push_back({std::move(id), priority, std::move(resolve)});
    std::stable_sort(previewResolvers_.begin(), previewResolvers_.end(),
                     [](const PreviewResolver &lhs, const PreviewResolver &rhs) {
                         return lhs.priority > rhs.priority;
                     });
}

bool NodeLibraryRegistry::resolvePreview(const GraphConfig &graph, NodeLibraryPreview &preview) const
{
    for (const auto &resolver : previewResolvers_)
    {
        NodeLibraryPreview candidate;
        if (resolver.resolve(graph, candidate))
        {
            preview = std::move(candidate);
            return true;
        }
    }
    return false;
}

} // namespace GryFlux
