/*************************************************************************************************************************
 * GryFluxUI - 类型化 SlotPacket 管线运行封装
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "slot_pipeline_runtime.h"

#include "framework/pipeline_runtime.h"
#include "framework/slot_packet.h"

#include <cstdint>
#include <memory>
#include <sstream>
#include <utility>

namespace
{

class SlotPacketSource : public GryFlux::DataSource
{
public:
    SlotPacketSource(size_t packetCount, GryFlux::SlotCounts counts)
        : packetCount_(packetCount), counts_(counts)
    {
    }

    std::unique_ptr<GryFlux::DataPacket> produce() override
    {
        // 槽位数量来自已编译图，而不是直接来自界面配置。
        if (next_ >= packetCount_)
        {
            setHasMore(false);
            return nullptr;
        }

        auto packet = std::make_unique<GryFlux::SlotPacket>(next_, counts_);
        next_++;
        if (next_ >= packetCount_)
        {
            setHasMore(false);
        }
        return packet;
    }

private:
    size_t packetCount_ = 0;
    GryFlux::SlotCounts counts_;
    uint64_t next_ = 0;
};

class CountingConsumer : public GryFlux::DataConsumer
{
public:
    void consume(std::unique_ptr<GryFlux::DataPacket>) override
    {
        consumed_++;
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

} // 匿名命名空间

SlotPipelineRunResult runSlotPipelineFromCompiled(const GryFlux::NodeRegistry &registry,
                                                  const GryFlux::ContextRegistry &contextRegistry,
                                                  const GryFlux::CompiledGraph &compiled,
                                                  size_t packetCount)
{
    auto consumer = std::make_shared<CountingConsumer>();

    GryFlux::PipelineComponents components;
    components.source = std::make_shared<SlotPacketSource>(packetCount, compiled.slotCounts);
    components.resourcePool = contextRegistry.createResourcePool(compiled.requiredContextTypes);
    components.consumer = consumer;
    components.packetCount = packetCount;

    GryFlux::PipelineRuntime runtime(registry, contextRegistry);
    auto stats = runtime.runCompiled(compiled,
                                     std::move(components),
                                     GryFlux::PipelineRunOptions{compiled.runtime.threadPoolSize,
                                                                 compiled.runtime.maxActivePackets});

    SlotPipelineRunResult result;
    result.packets = packetCount;
    result.consumed = consumer->consumed();
    result.failed = consumer->failed();
    result.slotCounts = compiled.slotCounts;
    result.durationMs = stats.durationMs;
    result.throughputPps = stats.throughputPps;
    return result;
}

SlotPipelineRunResult runSlotPipelineFromJson(const GryFlux::NodeRegistry &registry,
                                              const GryFlux::ContextRegistry &contextRegistry,
                                              const std::string &graphJson,
                                              size_t packetCount)
{
    GryFlux::PipelineRuntime runtime(registry, contextRegistry);
    auto compiled = runtime.compileJson(graphJson);
    return runSlotPipelineFromCompiled(registry, contextRegistry, compiled, packetCount);
}

std::string slotPipelineRunResultToJson(const SlotPipelineRunResult &result)
{
    std::ostringstream out;
    out << "{";
    out << "\"ok\": true, ";
    out << "\"packets\": " << result.packets << ", ";
    out << "\"consumed\": " << result.consumed << ", ";
    out << "\"failed\": " << result.failed << ", ";
    out << "\"image_slots\": " << result.slotCounts.images << ", ";
    out << "\"slots\": {";
    out << "\"images\": " << result.slotCounts.images << ", ";
    out << "\"tensors\": " << result.slotCounts.tensors << ", ";
    out << "\"detections\": " << result.slotCounts.detections << ", ";
    out << "\"tracks\": " << result.slotCounts.tracks << ", ";
    out << "\"metadata\": " << result.slotCounts.metadata << ", ";
    out << "\"scalars\": " << result.slotCounts.scalars << "}, ";
    out << "\"duration_ms\": " << result.durationMs << ", ";
    out << "\"throughput_pps\": " << result.throughputPps;
    out << "}";
    return out.str();
}
