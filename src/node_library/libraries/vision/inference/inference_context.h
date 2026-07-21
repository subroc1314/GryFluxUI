#pragma once

#include "common/vision_packet.h"
#include "framework/context.h"

#include <vector>

namespace GryFluxVision
{

// Hardware backends implement this contract and expose tensors in the framework's common format.
class InferenceContext : public GryFlux::Context
{
public:
    ~InferenceContext() override = default;

    virtual int modelWidth() const = 0;
    virtual int modelHeight() const = 0;
    virtual void infer(const std::vector<float> &hwcInput,
                       std::vector<InferenceTensor> &outputs) = 0;
};

} // namespace GryFluxVision
