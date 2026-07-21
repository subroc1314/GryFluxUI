#pragma once

#include "common/vision_packet.h"

#include <vector>

namespace GryFluxVision
{
bool isAscendYoloOutputSet(const std::vector<InferenceTensor> &rawOutputs);
std::vector<InferenceTensor> normalizeAscendYoloOutputs(const std::vector<InferenceTensor> &rawOutputs);
}
