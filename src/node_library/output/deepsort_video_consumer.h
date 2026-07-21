#pragma once

#include "output/result_consumer.h"
#include "tracking/deepsort/deepsort_tracker.h"

#include <opencv2/videoio.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>

namespace GryFluxVision
{

class DeepSortVideoConsumer : public ResultConsumer
{
public:
    DeepSortVideoConsumer(std::string outputPath,
                          double fps,
                          int width,
                          int height,
                          std::size_t featureDimension,
                          float maxCosineDistance,
                          int nnBudget,
                          int maxAge,
                          int nInit);
    ~DeepSortVideoConsumer() override;

    void consume(std::unique_ptr<GryFlux::DataPacket> packet) override;
    void consumeFailed(std::unique_ptr<GryFlux::DataPacket> packet) override;
    std::size_t written() const override { return written_; }
    std::size_t failed() const override { return failed_; }

private:
    void enqueue(std::unique_ptr<GryFlux::DataPacket> packet);
    void drainReadyFrames();
    void processFrame(GryFlux::DataPacket &packet);

    std::size_t featureDimension_ = 512;
    DeepSortTracker tracker_;
    cv::VideoWriter writer_;
    std::uint64_t expectedFrame_ = 0;
    std::size_t written_ = 0;
    std::size_t failed_ = 0;
    std::map<std::uint64_t, std::unique_ptr<GryFlux::DataPacket>> pending_;
};

} // namespace GryFluxVision
