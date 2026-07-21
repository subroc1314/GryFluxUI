#pragma once

#include "framework/data_source.h"
#include "framework/slot_packet.h"

#include <opencv2/videoio.hpp>

#include <cstddef>
#include <cstdint>
#include <string>

namespace GryFluxVision
{

class VideoFileSource : public GryFlux::DataSource
{
public:
    VideoFileSource(std::string path, GryFlux::SlotCounts counts, std::size_t frameLimit = 0);
    ~VideoFileSource() override;

    std::unique_ptr<GryFlux::DataPacket> produce() override;

    std::size_t size() const;
    double fps() const { return fps_; }
    int width() const { return width_; }
    int height() const { return height_; }

private:
    void readNextFrame();

    std::string path_;
    GryFlux::SlotCounts counts_;
    std::size_t frameLimit_ = 0;
    std::size_t totalFrames_ = 0;
    std::uint64_t frameIndex_ = 0;
    double fps_ = 25.0;
    int width_ = 0;
    int height_ = 0;
    cv::VideoCapture capture_;
    cv::Mat nextFrame_;
};

} // namespace GryFluxVision
