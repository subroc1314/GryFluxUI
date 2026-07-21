#pragma once

#include "output/result_consumer.h"

#include <atomic>
#include <filesystem>
#include <string>

namespace GryFluxVision
{

class DetectionImageConsumer : public ResultConsumer
{
public:
    explicit DetectionImageConsumer(std::string outputDirectory);

    void consume(std::unique_ptr<GryFlux::DataPacket> packet) override;
    void consumeFailed(std::unique_ptr<GryFlux::DataPacket> packet) override;
    std::size_t written() const override { return written_.load(std::memory_order_relaxed); }
    std::size_t failed() const override { return failed_.load(std::memory_order_relaxed); }

private:
    std::filesystem::path outputDirectory_;
    std::atomic<std::size_t> written_{0};
    std::atomic<std::size_t> failed_{0};
};

} // namespace GryFluxVision
