#pragma once

#include "framework/context_registry.h"
#include "framework/graph_compiler.h"
#include "framework/node_registry.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace GryFlux
{

struct NodeLibraryCapability
{
    std::string id;
    std::string displayName;
};

enum class NodeLibraryPreviewKind
{
    Image,
    Video
};

struct NodeLibraryPreviewItem
{
    std::string nodeId;
    std::string path;
    NodeLibraryPreviewKind kind = NodeLibraryPreviewKind::Image;
};

struct NodeLibraryPreview
{
    NodeLibraryPreviewItem input;
    NodeLibraryPreviewItem output;
};

class NodeLibraryRegistry
{
public:
    using SupportsGraph = std::function<bool(const CompiledGraph &)>;
    using RunGraph = std::function<std::string(const NodeRegistry &,
                                               const ContextRegistry &,
                                               const CompiledGraph &,
                                               std::size_t)>;
    using ResolvePreview = std::function<bool(const GraphConfig &, NodeLibraryPreview &)>;

    NodeLibraryRegistry(NodeRegistry &nodes, ContextRegistry &contexts);

    NodeRegistry &nodes() noexcept { return nodes_; }
    ContextRegistry &contexts() noexcept { return contexts_; }
    const NodeRegistry &nodes() const noexcept { return nodes_; }
    const ContextRegistry &contexts() const noexcept { return contexts_; }

    void addCapability(std::string id, std::string displayName);
    const std::vector<NodeLibraryCapability> &capabilities() const noexcept { return capabilities_; }

    void addPipelineRunner(std::string id,
                           int priority,
                           SupportsGraph supports,
                           RunGraph run);
    std::string run(const CompiledGraph &graph, std::size_t packetCount = 0) const;

    void addPreviewResolver(std::string id,
                            int priority,
                            ResolvePreview resolve);
    bool resolvePreview(const GraphConfig &graph, NodeLibraryPreview &preview) const;

private:
    struct PipelineRunner
    {
        std::string id;
        int priority = 0;
        SupportsGraph supports;
        RunGraph run;
    };

    struct PreviewResolver
    {
        std::string id;
        int priority = 0;
        ResolvePreview resolve;
    };

    NodeRegistry &nodes_;
    ContextRegistry &contexts_;
    std::vector<NodeLibraryCapability> capabilities_;
    std::vector<PipelineRunner> runners_;
    std::vector<PreviewResolver> previewResolvers_;
};

} // namespace GryFlux
