#pragma once

#include "framework/data_source.h"
#include "framework/slot_packet.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace GryFluxVision
{

class ImageDirectorySource : public GryFlux::DataSource
{
public:
    ImageDirectorySource(std::string directory, GryFlux::SlotCounts counts, std::size_t packetLimit = 0);

    std::unique_ptr<GryFlux::DataPacket> produce() override;
    std::size_t size() const;

private:
    static bool isSupportedImage(const std::filesystem::path &path);

    std::filesystem::path directory_;
    GryFlux::SlotCounts counts_;
    std::size_t packetLimit_ = 0;
    std::vector<std::filesystem::path> imageFiles_;
    std::size_t cursor_ = 0;
};

} // namespace GryFluxVision
