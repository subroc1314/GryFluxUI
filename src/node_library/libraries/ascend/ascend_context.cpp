#include "ascend_context.h"
#include "ascend_output_adapter.h"

#include "utils/logger.h"

#include <mutex>
#include <sstream>
#include <stdexcept>

namespace GryFluxVision
{
namespace
{
std::mutex gAclMutex;
std::size_t gAclUsers = 0;
std::vector<std::size_t> gDeviceUsers;

void check(aclError code, const char *operation)
{
    if (code != ACL_ERROR_NONE)
    {
        throw std::runtime_error(std::string(operation) + " failed, code=" + std::to_string(code));
    }
}

void acquireAcl(int device)
{
    std::lock_guard<std::mutex> lock(gAclMutex);
    if (gAclUsers == 0) check(aclInit(nullptr), "aclInit");
    if (device < 0)
    {
        if (gAclUsers == 0) aclFinalize();
        throw std::invalid_argument("Ascend device_id must be non-negative");
    }
    if (gDeviceUsers.size() <= static_cast<std::size_t>(device)) gDeviceUsers.resize(static_cast<std::size_t>(device) + 1);
    if (gDeviceUsers[static_cast<std::size_t>(device)] == 0)
    {
        const auto code = aclrtSetDevice(device);
        if (code != ACL_ERROR_NONE)
        {
            if (gAclUsers == 0) aclFinalize();
            check(code, "aclrtSetDevice");
        }
    }
    ++gDeviceUsers[static_cast<std::size_t>(device)];
    ++gAclUsers;
}

void releaseAcl(int device) noexcept
{
    std::lock_guard<std::mutex> lock(gAclMutex);
    if (gAclUsers == 0 || device < 0 || static_cast<std::size_t>(device) >= gDeviceUsers.size()) return;
    auto &users = gDeviceUsers[static_cast<std::size_t>(device)];
    if (users == 0) return;
    if (--users == 0)
    {
        aclrtSetDevice(device);
        aclrtResetDevice(device);
    }
    if (--gAclUsers == 0) aclFinalize();
}

std::vector<int64_t> dimsOf(const aclmdlIODims &dims)
{
    return std::vector<int64_t>(dims.dims, dims.dims + dims.dimCount);
}

std::string describeTensor(const AscendTensorDesc &desc)
{
    std::ostringstream out;
    out << '[';
    for (std::size_t i = 0; i < desc.dims.size(); ++i)
    {
        if (i != 0) out << ',';
        out << desc.dims[i];
    }
    out << "] dtype=" << static_cast<int>(desc.dtype) << " bytes=" << desc.bytes;
    return out.str();
}

} // namespace

AscendContext::AscendContext(std::string modelPath, int deviceId)
    : deviceId_(deviceId), modelPath_(std::move(modelPath))
{
    acquireAcl(deviceId_);
    environmentAcquired_ = true;
    try
    {
        check(aclrtCreateContext(&context_, deviceId_), "aclrtCreateContext");
        check(aclrtSetCurrentContext(context_), "aclrtSetCurrentContext");
        check(aclrtCreateStream(&stream_), "aclrtCreateStream");
        check(aclmdlLoadFromFile(modelPath_.c_str(), &modelId_), "aclmdlLoadFromFile");
        modelLoaded_ = true;
        modelDesc_ = aclmdlCreateDesc();
        if (!modelDesc_) throw std::runtime_error("aclmdlCreateDesc returned null");
        check(aclmdlGetDesc(modelDesc_, modelId_), "aclmdlGetDesc");
        queryDescs();
        if (inputDescs_.size() != 1) throw std::runtime_error("Ascend YOLOX requires exactly one input");
        if (inputDescs_[0].dims.size() < 4 || inputDescs_[0].dims[1] != 3)
            throw std::runtime_error("Ascend YOLOX input must be NCHW with three channels");
        modelHeight_ = static_cast<int>(inputDescs_[0].dims[inputDescs_[0].dims.size() - 2]);
        modelWidth_ = static_cast<int>(inputDescs_[0].dims[inputDescs_[0].dims.size() - 1]);
        createDatasets();
        LOG.info("Ascend OM loaded: %s input=%dx%d outputs=%zu device=%d", modelPath_.c_str(), modelWidth_, modelHeight_, outputDescs_.size(), deviceId_);
    }
    catch (...)
    {
        destroy();
        throw;
    }
}

void AscendContext::createDatasets()
{
    inputDataset_ = aclmdlCreateDataset();
    outputDataset_ = aclmdlCreateDataset();
    if (!inputDataset_ || !outputDataset_) throw std::runtime_error("aclmdlCreateDataset returned null");

    auto addBuffer = [](aclmdlDataset *dataset, void *ptr, std::size_t bytes) {
        auto *buffer = aclCreateDataBuffer(ptr, bytes);
        if (!buffer) throw std::runtime_error("aclCreateDataBuffer returned null");
        const auto code = aclmdlAddDatasetBuffer(dataset, buffer);
        if (code != ACL_ERROR_NONE)
        {
            aclDestroyDataBuffer(buffer);
            check(code, "aclmdlAddDatasetBuffer");
        }
    };

    inputDeviceBuffers_.resize(inputDescs_.size(), nullptr);
    for (std::size_t i = 0; i < inputDescs_.size(); ++i)
    {
        check(aclrtMalloc(&inputDeviceBuffers_[i], inputDescs_[i].bytes, ACL_MEM_MALLOC_NORMAL_ONLY),
              "aclrtMalloc input");
        addBuffer(inputDataset_, inputDeviceBuffers_[i], inputDescs_[i].bytes);
    }
    outputDeviceBuffers_.resize(outputDescs_.size(), nullptr);
    for (std::size_t i = 0; i < outputDescs_.size(); ++i)
    {
        check(aclrtMalloc(&outputDeviceBuffers_[i], outputDescs_[i].bytes, ACL_MEM_MALLOC_NORMAL_ONLY),
              "aclrtMalloc output");
        addBuffer(outputDataset_, outputDeviceBuffers_[i], outputDescs_[i].bytes);
    }
}

AscendContext::~AscendContext() { destroy(); }

void AscendContext::queryDescs()
{
    const auto inputCount = aclmdlGetNumInputs(modelDesc_);
    inputDescs_.resize(inputCount);
    for (std::size_t i = 0; i < inputCount; ++i)
    {
        aclmdlIODims dims{};
        check(aclmdlGetInputDims(modelDesc_, i, &dims), "aclmdlGetInputDims");
        inputDescs_[i] = {aclmdlGetInputDataType(modelDesc_, i), dimsOf(dims), aclmdlGetInputSizeByIndex(modelDesc_, i)};
        LOG.info("Ascend model input[%zu]: %s", i, describeTensor(inputDescs_[i]).c_str());
    }
    const auto outputCount = aclmdlGetNumOutputs(modelDesc_);
    outputDescs_.resize(outputCount);
    for (std::size_t i = 0; i < outputCount; ++i)
    {
        aclmdlIODims dims{};
        check(aclmdlGetOutputDims(modelDesc_, i, &dims), "aclmdlGetOutputDims");
        outputDescs_[i] = {aclmdlGetOutputDataType(modelDesc_, i), dimsOf(dims), aclmdlGetOutputSizeByIndex(modelDesc_, i)};
        LOG.info("Ascend model output[%zu]: %s", i, describeTensor(outputDescs_[i]).c_str());
    }
}

void AscendContext::infer(const std::vector<float> &hwcInput,
                          std::vector<InferenceTensor> &outputs)
{
    check(aclrtSetCurrentContext(context_), "aclrtSetCurrentContext");
    const auto &inputDesc = inputDescs_.front();
    const auto pixels = static_cast<std::size_t>(modelWidth_) * modelHeight_;
    if (inputDesc.dtype != ACL_FLOAT || hwcInput.size() != pixels * 3 ||
        hwcInput.size() * sizeof(float) != inputDesc.bytes)
        throw std::runtime_error("Ascend YOLOX input dtype or size does not match the OM model");

    std::vector<float> nchw(hwcInput.size());
    for (std::size_t pixel = 0; pixel < pixels; ++pixel)
    {
        nchw[pixel] = hwcInput[pixel * 3];
        nchw[pixels + pixel] = hwcInput[pixel * 3 + 1];
        nchw[pixels * 2 + pixel] = hwcInput[pixel * 3 + 2];
    }

    check(aclrtMemcpy(inputDeviceBuffers_[0], inputDesc.bytes, nchw.data(), inputDesc.bytes, ACL_MEMCPY_HOST_TO_DEVICE), "aclrtMemcpy H2D");
    check(aclmdlExecuteAsync(modelId_, inputDataset_, outputDataset_, stream_), "aclmdlExecuteAsync");
    check(aclrtSynchronizeStream(stream_), "aclrtSynchronizeStream");

    std::vector<InferenceTensor> rawOutputs(outputDescs_.size());
    for (std::size_t i = 0; i < outputDescs_.size(); ++i)
    {
        const auto &desc = outputDescs_[i];
        if (desc.dtype != ACL_FLOAT) throw std::runtime_error("Ascend YOLOX outputs must be float32");
        auto &output = rawOutputs[i];
        output.data.resize(desc.bytes / sizeof(float));
        output.dims.assign(desc.dims.begin(), desc.dims.end());
        output.layout = TensorLayout::Unknown;
        output.channels = output.height = output.width = 0;
        check(aclrtMemcpy(output.data.data(), desc.bytes, outputDeviceBuffers_[i], desc.bytes, ACL_MEMCPY_DEVICE_TO_HOST), "aclrtMemcpy D2H");
    }
    outputs = isAscendYoloOutputSet(rawOutputs)
                  ? normalizeAscendYoloOutputs(rawOutputs)
                  : std::move(rawOutputs);
}

void AscendContext::destroy() noexcept
{
    if (context_) aclrtSetCurrentContext(context_);
    auto destroyDataset = [](aclmdlDataset *&dataset) {
        if (!dataset) return;
        const auto bufferCount = aclmdlGetDatasetNumBuffers(dataset);
        for (std::size_t i = 0; i < bufferCount; ++i)
        {
            aclDestroyDataBuffer(aclmdlGetDatasetBuffer(dataset, i));
        }
        aclmdlDestroyDataset(dataset);
        dataset = nullptr;
    };
    destroyDataset(inputDataset_);
    destroyDataset(outputDataset_);
    for (auto *&ptr : inputDeviceBuffers_)
    {
        if (ptr) aclrtFree(ptr);
        ptr = nullptr;
    }
    for (auto *&ptr : outputDeviceBuffers_)
    {
        if (ptr) aclrtFree(ptr);
        ptr = nullptr;
    }
    if (modelDesc_) { aclmdlDestroyDesc(modelDesc_); modelDesc_ = nullptr; }
    if (modelLoaded_) { aclmdlUnload(modelId_); modelLoaded_ = false; }
    if (stream_) { aclrtDestroyStream(stream_); stream_ = nullptr; }
    if (context_) { aclrtDestroyContext(context_); context_ = nullptr; }
    if (environmentAcquired_) { releaseAcl(deviceId_); environmentAcquired_ = false; }
}

std::vector<std::shared_ptr<GryFlux::Context>> createAscendContexts(const GryFlux::NodeParams &params)
{
    const auto path = params.getOr<std::string>("model_path", "data/model/yolox_s.om");
    const auto device = static_cast<int>(params.getOr<int64_t>("device_id", 0));
    const auto count = static_cast<std::size_t>(params.getOr<int64_t>("npu_instances", 1));
    if (count == 0) throw std::invalid_argument("npu_instances must be greater than zero");
    std::vector<std::shared_ptr<GryFlux::Context>> result;
    result.reserve(count);
    for (std::size_t i = 0; i < count; ++i) result.push_back(std::make_shared<AscendContext>(path, device));
    return result;
}

} // namespace GryFluxVision
