#include "source/image_directory_input_node.h"

#include "common/vision_packet.h"

#include <stdexcept>

namespace GryFluxVision
{

void ImageDirectoryInputNode::execute(GryFlux::DataPacket &packet, GryFlux::Context &)
{
    auto &visionPacket = static_cast<VisionPacket &>(packet);
    if (visionPacket.sourceImage.empty())
    {
        throw std::runtime_error("图片输入节点收到空图像");
    }
    visionPacket.originalImage = visionPacket.sourceImage;
    visionPacket.image(outputSlot_) = visionPacket.sourceImage;
}

} // namespace GryFluxVision
