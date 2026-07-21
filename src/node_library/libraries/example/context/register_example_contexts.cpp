/*************************************************************************************************************************
 * GryFluxUI - 示例 Context 注册
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "context/register_example_contexts.h"
#include "context/AdderContext.h"
#include "context/MultiplierContext.h"
#include "framework/node_library.h"
#include <memory>

void registerExampleContexts(GryFlux::ContextRegistry &registry)
{
    using GryFlux::NodeLibrary::registerContext;

    registerContext<AdderContext>(
        registry,
        {"example.adder.balanced", "Adder / Balanced", "example.adder", true},
        [](std::size_t index, const GryFlux::NodeParams &) {
            return std::make_shared<AdderContext>(static_cast<int>(index), 5);
        },
        "instances",
        2);
    registerContext<AdderContext>(
        registry,
        {"example.adder.low_latency", "Adder / Low latency", "example.adder", false},
        [](std::size_t index, const GryFlux::NodeParams &) {
            return std::make_shared<AdderContext>(static_cast<int>(index), 0);
        });

    registerContext<MultiplierContext>(
        registry,
        {"example.multiplier.balanced", "Multiplier / Balanced", "example.multiplier", true},
        [](std::size_t index, const GryFlux::NodeParams &) {
            return std::make_shared<MultiplierContext>(static_cast<int>(index), 10);
        },
        "instances",
        2);
    registerContext<MultiplierContext>(
        registry,
        {"example.multiplier.low_latency", "Multiplier / Low latency", "example.multiplier", false},
        [](std::size_t index, const GryFlux::NodeParams &) {
            return std::make_shared<MultiplierContext>(static_cast<int>(index), 0);
        });
}
