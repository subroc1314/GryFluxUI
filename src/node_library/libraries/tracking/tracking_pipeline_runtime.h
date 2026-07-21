#pragma once

#include "framework/context_registry.h"
#include "framework/graph_compiler.h"
#include "framework/node_registry.h"

#include <cstddef>
#include <string>

namespace GryFluxTracking
{

struct RunResult
{
    std::size_t packets = 0;
    std::size_t written = 0;
    std::size_t failed = 0;
    long long durationMs = 0;
    double throughputPps = 0.0;
};

bool isTrackingGraph(const GryFlux::CompiledGraph &compiled);
RunResult runFromCompiled(const GryFlux::NodeRegistry &registry,
                          const GryFlux::ContextRegistry &contextRegistry,
                          const GryFlux::CompiledGraph &compiled,
                          std::size_t packetCount = 0);
std::string runResultToJson(const RunResult &result);

} // namespace GryFluxTracking
