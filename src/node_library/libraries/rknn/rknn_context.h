#pragma once

#include "inference/inference_context.h"

#include <cstddef>
#include <cstdint>
#include <rknn_api.h>
#include <string>
#include <utility>
#include <vector>

namespace GryFluxVision
{

class RknnContext : public InferenceContext
{
public:
    RknnContext(int deviceId, const std::string &modelPath);
    ~RknnContext() override;

    int modelWidth() const override { return modelWidth_; }
    int modelHeight() const override { return modelHeight_; }
    std::size_t outputCount() const { return outputAttrs_.size(); }

    void infer(const std::vector<float> &hwcInput,
               std::vector<InferenceTensor> &outputs) override;

    void setInput(const std::vector<std::uint8_t> &data);
    void runInference();
    std::pair<const float *, std::size_t> output(std::size_t index) const;
    const rknn_tensor_attr &outputAttr(std::size_t index) const;

private:
    static rknn_core_mask coreMask(int deviceId);
    static std::uint16_t floatToFp16(float value);
    void releaseResources();

    rknn_context context_ = 0;
    int modelWidth_ = 0;
    int modelHeight_ = 0;
    rknn_tensor_type inputType_ = RKNN_TENSOR_UINT8;
    std::vector<std::uint8_t> modelData_;
    rknn_tensor_attr inputAttr_{};
    std::vector<rknn_tensor_attr> outputAttrs_;
    std::vector<std::uint8_t> inputU8_;
    std::vector<std::uint16_t> inputFp16_;
    std::vector<std::vector<float>> outputData_;
};

} // namespace GryFluxVision
