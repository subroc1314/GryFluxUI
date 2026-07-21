#pragma once

#include "inference/inference_context.h"
#include "framework/graph/node_params.h"

#include <acl/acl.h>
#include <acl/acl_mdl.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace GryFluxVision
{

struct AscendTensorDesc
{
    aclDataType dtype = ACL_DT_UNDEFINED;
    std::vector<int64_t> dims;
    std::size_t bytes = 0;
};

class AscendContext : public InferenceContext
{
public:
    AscendContext(std::string modelPath, int deviceId = 0);
    ~AscendContext() override;

    const std::vector<AscendTensorDesc> &outputs() const { return outputDescs_; }
    int modelWidth() const override { return modelWidth_; }
    int modelHeight() const override { return modelHeight_; }

    void infer(const std::vector<float> &hwcInput,
               std::vector<InferenceTensor> &outputs) override;

private:
    void destroy() noexcept;
    void queryDescs();
    void createDatasets();
    int deviceId_ = 0;
    std::string modelPath_;
    bool environmentAcquired_ = false;
    bool modelLoaded_ = false;
    aclrtContext context_ = nullptr;
    aclrtStream stream_ = nullptr;
    uint32_t modelId_ = 0;
    aclmdlDesc *modelDesc_ = nullptr;
    std::vector<AscendTensorDesc> inputDescs_;
    std::vector<AscendTensorDesc> outputDescs_;
    std::vector<void *> inputDeviceBuffers_;
    std::vector<void *> outputDeviceBuffers_;
    aclmdlDataset *inputDataset_ = nullptr;
    aclmdlDataset *outputDataset_ = nullptr;
    int modelWidth_ = 0;
    int modelHeight_ = 0;
};

std::vector<std::shared_ptr<GryFlux::Context>> createAscendContexts(
    const GryFlux::NodeParams &params);

} // namespace GryFluxVision
