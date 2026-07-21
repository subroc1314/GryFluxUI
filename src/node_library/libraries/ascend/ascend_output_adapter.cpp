#include "ascend_output_adapter.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace GryFluxVision
{
namespace
{
InferenceTensor toNchw(const InferenceTensor &input, std::size_t expectedChannels)
{
    if (input.dims.size() != 4) throw std::runtime_error("Ascend YOLOX output must have four dimensions");
    InferenceTensor output;
    output.layout = TensorLayout::NCHW;
    output.channels = expectedChannels;
    if (input.dims[1] == expectedChannels)
    {
        output.height = input.dims[2];
        output.width = input.dims[3];
        output.data = input.data;
    }
    else if (input.dims[3] == expectedChannels)
    {
        output.height = input.dims[1];
        output.width = input.dims[2];
        const std::size_t plane = output.height * output.width;
        output.data.resize(expectedChannels * plane);
        for (std::size_t y = 0; y < output.height; ++y)
            for (std::size_t x = 0; x < output.width; ++x)
                for (std::size_t c = 0; c < expectedChannels; ++c)
                    output.data[c * plane + y * output.width + x] =
                        input.data[(y * output.width + x) * expectedChannels + c];
    }
    else
    {
        throw std::runtime_error("Ascend YOLOX output channel axis is unsupported");
    }
    if (output.data.size() != expectedChannels * output.height * output.width)
        throw std::runtime_error("Ascend YOLOX output element count is invalid");
    output.dims = {1, output.channels, output.height, output.width};
    return output;
}
} // namespace

bool isAscendYoloOutputSet(const std::vector<InferenceTensor> &rawOutputs)
{
    auto hasChannels = [](const InferenceTensor &tensor, std::size_t channels) {
        return tensor.dims.size() == 4 &&
               (tensor.dims[1] == channels || tensor.dims[3] == channels);
    };
    if (rawOutputs.size() == 3)
    {
        return std::all_of(rawOutputs.begin(), rawOutputs.end(),
                           [&](const InferenceTensor &tensor) { return hasChannels(tensor, 85); });
    }
    if (rawOutputs.size() != 9) return false;
    for (std::size_t scale = 0; scale < 3; ++scale)
    {
        if (!hasChannels(rawOutputs[scale * 3], 4) ||
            !hasChannels(rawOutputs[scale * 3 + 1], 1) ||
            !hasChannels(rawOutputs[scale * 3 + 2], 80))
        {
            return false;
        }
    }
    return true;
}

std::vector<InferenceTensor> normalizeAscendYoloOutputs(const std::vector<InferenceTensor> &rawOutputs)
{
    std::vector<InferenceTensor> outputs;
    outputs.reserve(3);
    if (rawOutputs.size() == 3)
    {
        for (const auto &raw : rawOutputs) outputs.push_back(toNchw(raw, 85));
        return outputs;
    }
    if (rawOutputs.size() != 9)
        throw std::runtime_error("Ascend YOLOX expects either 3 merged outputs or 9 split outputs");

    auto sigmoid = [](float value) { return 1.0f / (1.0f + std::exp(-value)); };
    for (std::size_t scale = 0; scale < 3; ++scale)
    {
        const auto reg = toNchw(rawOutputs[scale * 3], 4);
        const auto obj = toNchw(rawOutputs[scale * 3 + 1], 1);
        const auto cls = toNchw(rawOutputs[scale * 3 + 2], 80);
        if (reg.height != obj.height || reg.width != obj.width || cls.height != reg.height || cls.width != reg.width)
            throw std::runtime_error("Ascend YOLOX split output layout is unsupported");

        InferenceTensor merged;
        merged.layout = TensorLayout::NCHW;
        merged.channels = 85;
        merged.height = reg.height;
        merged.width = reg.width;
        merged.dims = {1, merged.channels, merged.height, merged.width};
        const std::size_t plane = merged.height * merged.width;
        merged.data.resize(merged.channels * plane);
        std::copy(reg.data.begin(), reg.data.end(), merged.data.begin());
        std::transform(obj.data.begin(), obj.data.end(), merged.data.begin() + 4 * plane, sigmoid);
        std::transform(cls.data.begin(), cls.data.end(), merged.data.begin() + 5 * plane, sigmoid);
        outputs.push_back(std::move(merged));
    }
    return outputs;
}
} // namespace GryFluxVision
