#include "source/video_file_source.h"

#include "common/vision_packet.h"
#include "utils/logger.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace GryFluxVision
{

VideoFileSource::VideoFileSource(std::string path,
                                 GryFlux::SlotCounts counts,
                                 std::size_t frameLimit)
    : path_(std::move(path)),
      counts_(counts),
      frameLimit_(frameLimit),
      capture_(path_)
{
    if (!capture_.isOpened())
    {
        throw std::runtime_error("无法打开输入视频: " + path_);
    }

    fps_ = capture_.get(cv::CAP_PROP_FPS);
    if (!std::isfinite(fps_) || fps_ <= 0.0)
    {
        fps_ = 25.0;
    }
    width_ = static_cast<int>(capture_.get(cv::CAP_PROP_FRAME_WIDTH));
    height_ = static_cast<int>(capture_.get(cv::CAP_PROP_FRAME_HEIGHT));
    const double frameCount = capture_.get(cv::CAP_PROP_FRAME_COUNT);
    if (std::isfinite(frameCount) && frameCount > 0.0)
    {
        totalFrames_ = static_cast<std::size_t>(frameCount);
    }

    readNextFrame();
    LOG.info("视频文件输入源: path=%s fps=%.2f size=%dx%d frames=%zu",
             path_.c_str(), fps_, width_, height_, size());
}

VideoFileSource::~VideoFileSource()
{
    capture_.release();
}

std::size_t VideoFileSource::size() const
{
    if (frameLimit_ == 0)
    {
        return totalFrames_;
    }
    return totalFrames_ == 0 ? frameLimit_ : std::min(frameLimit_, totalFrames_);
}

std::unique_ptr<GryFlux::DataPacket> VideoFileSource::produce()
{
    if (!hasMore() || nextFrame_.empty())
    {
        return nullptr;
    }

    auto packet = std::make_unique<VisionPacket>(frameIndex_, counts_);
    packet->sourceImage = nextFrame_.clone();
    packet->imagePath = path_;
    ++frameIndex_;
    readNextFrame();
    return packet;
}

void VideoFileSource::readNextFrame()
{
    if (frameLimit_ > 0 && frameIndex_ >= frameLimit_)
    {
        nextFrame_.release();
        setHasMore(false);
        return;
    }
    capture_ >> nextFrame_;
    setHasMore(!nextFrame_.empty());
}

} // namespace GryFluxVision
