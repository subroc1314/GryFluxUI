/*************************************************************************************************************************
 * GryFluxUI - 示例 Context 注册
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "context/register_example_contexts.h"
#include "context/AdderContext.h"
#include "context/MultiplierContext.h"
#include <memory>
#include <vector>

namespace
{

template <typename T>
GryFlux::ContextRegistry::Factory contextFactory(size_t instanceCount, int delayMs)
{
    return [instanceCount, delayMs] {
        std::vector<std::shared_ptr<GryFlux::Context>> contexts;
        contexts.reserve(instanceCount);
        for (size_t i = 0; i < instanceCount; ++i)
        {
            contexts.push_back(std::make_shared<T>(static_cast<int>(i), delayMs));
        }
        return contexts;
    };
}

} // 匿名命名空间

void registerExampleContexts(GryFlux::ContextRegistry &registry)
{
    registry.registerContext(
        {"example.adder.balanced", "Adder / Balanced", "example.adder", true},
        contextFactory<AdderContext>(2, 5));
    registry.registerContext(
        {"example.adder.low_latency", "Adder / Low latency", "example.adder", false},
        contextFactory<AdderContext>(1, 0));

    registry.registerContext(
        {"example.multiplier.balanced", "Multiplier / Balanced", "example.multiplier", true},
        contextFactory<MultiplierContext>(2, 10));
    registry.registerContext(
        {"example.multiplier.low_latency", "Multiplier / Low latency", "example.multiplier", false},
        contextFactory<MultiplierContext>(1, 0));
}
