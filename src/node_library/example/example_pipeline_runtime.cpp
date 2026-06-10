/*************************************************************************************************************************
 * GryFluxUI - 示例管线运行封装
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "example_pipeline_runtime.h"
#include "context/AdderContext.h"
#include "context/MultiplierContext.h"
#include "framework/pipeline_runtime.h"
#include "framework/resource_pool.h"
#include "packet/simple_data_packet.h"
#include "source/simple_data_source.h"

#include <cmath>
#include <memory>
#include <numeric>
#include <sstream>
#include <vector>

namespace
{

class ApiResultConsumer : public GryFlux::DataConsumer
{
public:
    void consume(std::unique_ptr<GryFlux::DataPacket> packet) override
    {
        auto &p = static_cast<SimpleDataPacket &>(*packet);
        const float expectedOut = 18.0f * static_cast<float>(p.id) - 1.0f;
        const float sum = std::accumulate(p.jVec.begin(), p.jVec.end(), 0.0f);
        const float expectedSum = static_cast<float>(SimpleDataPacket::kVecSize) * expectedOut;
        const float error = std::abs(sum - expectedSum);
        if (error < 0.001f)
        {
            consumed_++;
        }
        else
        {
            failed_++;
        }
    }

    void consumeFailed(std::unique_ptr<GryFlux::DataPacket>) override
    {
        failed_++;
    }

    size_t consumed() const { return consumed_; }
    size_t failed() const { return failed_; }

private:
    size_t consumed_ = 0;
    size_t failed_ = 0;
};

std::shared_ptr<GryFlux::ResourcePool> buildExampleResourcePool()
{
    // 示例使用固定资源数量，便于保持压测结果可预测。
    constexpr size_t kAdderInstances = 2;
    constexpr size_t kMultiplierInstances = 2;
    constexpr int kAdderDelayMs = 5;
    constexpr int kMultiplierDelayMs = 10;

    auto resourcePool = std::make_shared<GryFlux::ResourcePool>();

    std::vector<std::shared_ptr<GryFlux::Context>> adderContexts;
    adderContexts.reserve(kAdderInstances);
    for (size_t i = 0; i < kAdderInstances; ++i)
    {
        adderContexts.push_back(std::make_shared<AdderContext>(static_cast<int>(i), kAdderDelayMs));
    }
    resourcePool->registerResourceType("adder", std::move(adderContexts));

    std::vector<std::shared_ptr<GryFlux::Context>> multiplierContexts;
    multiplierContexts.reserve(kMultiplierInstances);
    for (size_t i = 0; i < kMultiplierInstances; ++i)
    {
        multiplierContexts.push_back(std::make_shared<MultiplierContext>(static_cast<int>(i), kMultiplierDelayMs));
    }
    resourcePool->registerResourceType("multiplier", std::move(multiplierContexts));

    return resourcePool;
}

} // 匿名命名空间

ExamplePipelineRunResult runExamplePipelineFromJson(const GryFlux::NodeRegistry &registry,
                                                    const std::string &graphJson,
                                                    size_t packetCount)
{
    GryFlux::PipelineRuntime runtime(registry);
    auto compiled = runtime.compileJson(graphJson);
    return runExamplePipelineFromCompiled(registry, compiled, packetCount);
}

ExamplePipelineRunResult runExamplePipelineFromCompiled(const GryFlux::NodeRegistry &registry,
                                                        const GryFlux::CompiledGraph &compiled,
                                                        size_t packetCount)
{
    constexpr int kProducerTimeMs = 0;
    constexpr size_t kThreadPoolSize = 8;
    constexpr size_t kMaxActivePackets = 4;

    auto consumer = std::make_shared<ApiResultConsumer>();

    GryFlux::PipelineComponents components;
    components.source = std::make_shared<SimpleDataSource>(static_cast<int>(packetCount), kProducerTimeMs);
    components.resourcePool = buildExampleResourcePool();
    components.consumer = consumer;
    components.packetCount = packetCount;

    GryFlux::PipelineRuntime runtime(registry);
    auto stats = runtime.runCompiled(compiled,
                                     std::move(components),
                                     GryFlux::PipelineRunOptions{kThreadPoolSize, kMaxActivePackets});

    ExamplePipelineRunResult result;
    result.packets = packetCount;
    result.consumed = consumer->consumed();
    result.failed = consumer->failed();
    result.durationMs = stats.durationMs;
    result.throughputPps = stats.throughputPps;
    return result;
}

std::string examplePipelineRunResultToJson(const ExamplePipelineRunResult &result)
{
    std::ostringstream out;
    out << "{";
    out << "\"ok\": true, ";
    out << "\"packets\": " << result.packets << ", ";
    out << "\"consumed\": " << result.consumed << ", ";
    out << "\"failed\": " << result.failed << ", ";
    out << "\"duration_ms\": " << result.durationMs << ", ";
    out << "\"throughput_pps\": " << result.throughputPps;
    out << "}";
    return out.str();
}
