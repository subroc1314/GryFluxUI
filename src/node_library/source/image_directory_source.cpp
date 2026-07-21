#include "source/image_directory_source.h"

#include "common/vision_packet.h"
#include "utils/logger.h"

#include <opencv2/imgcodecs.hpp>

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace GryFluxVision
{

ImageDirectorySource::ImageDirectorySource(std::string directory,
                                           GryFlux::SlotCounts counts,
                                           std::size_t packetLimit)
    : directory_(std::move(directory)), counts_(counts), packetLimit_(packetLimit)
{
    if (!std::filesystem::exists(directory_) || !std::filesystem::is_directory(directory_))
    {
        throw std::runtime_error("图片输入目录无效: " + directory_.string());
    }
    for (const auto &entry : std::filesystem::directory_iterator(directory_))
    {
        if (entry.is_regular_file() && isSupportedImage(entry.path()))
        {
            imageFiles_.push_back(entry.path());
        }
    }
    std::sort(imageFiles_.begin(), imageFiles_.end());
    setHasMore(size() > 0);
    LOG.info("图片目录输入源: dir=%s files=%zu", directory_.string().c_str(), size());
}

std::size_t ImageDirectorySource::size() const
{
    return packetLimit_ == 0 ? imageFiles_.size() : std::min(packetLimit_, imageFiles_.size());
}

std::unique_ptr<GryFlux::DataPacket> ImageDirectorySource::produce()
{
    while (cursor_ < size())
    {
        const auto path = imageFiles_[cursor_++];
        cv::Mat image = cv::imread(path.string(), cv::IMREAD_COLOR);
        if (image.empty())
        {
            LOG.warning("无法读取图片，已跳过: %s", path.string().c_str());
            continue;
        }
        auto packet = std::make_unique<VisionPacket>(cursor_ - 1, counts_);
        packet->imagePath = path.string();
        packet->sourceImage = std::move(image);
        setHasMore(cursor_ < size());
        return packet;
    }
    setHasMore(false);
    return nullptr;
}

bool ImageDirectorySource::isSupportedImage(const std::filesystem::path &path)
{
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char value) {
        return static_cast<char>(std::tolower(value));
    });
    return extension == ".jpg" || extension == ".jpeg" || extension == ".png" || extension == ".bmp";
}

} // namespace GryFluxVision
