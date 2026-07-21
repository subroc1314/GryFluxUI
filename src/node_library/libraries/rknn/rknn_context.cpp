#include "rknn_context.h"

#include "utils/logger.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace GryFluxVision
{
namespace
{

void checkRknn(int result, const char *operation)
{
    if (result < 0)
    {
        throw std::runtime_error(std::string(operation) + " failed, ret=" + std::to_string(result));
    }
}

} // namespace

RknnContext::RknnContext(int deviceId, const std::string &modelPath)
{
    std::ifstream stream(modelPath, std::ios::binary);
    if (!stream)
    {
        throw std::runtime_error("无法打开 RKNN 模型: " + modelPath);
    }
    stream.seekg(0, std::ios::end);
    const auto length = stream.tellg();
    if (length <= 0)
    {
        throw std::runtime_error("RKNN 模型为空: " + modelPath);
    }
    stream.seekg(0, std::ios::beg);
    modelData_.resize(static_cast<std::size_t>(length));
    stream.read(reinterpret_cast<char *>(modelData_.data()), static_cast<std::streamsize>(length));
    if (!stream)
    {
        throw std::runtime_error("读取 RKNN 模型失败: " + modelPath);
    }

    checkRknn(rknn_init(&context_, modelData_.data(), modelData_.size(), 0, nullptr), "rknn_init");
    checkRknn(rknn_set_core_mask(context_, coreMask(deviceId)), "rknn_set_core_mask");

    rknn_input_output_num ioCount{};
    checkRknn(rknn_query(context_, RKNN_QUERY_IN_OUT_NUM, &ioCount, sizeof(ioCount)), "rknn_query(io_num)");
    if (ioCount.n_input != 1 || ioCount.n_output < 1)
    {
        throw std::runtime_error("RKNN 推理节点要求模型包含一个输入和至少一个输出");
    }

    inputAttr_.index = 0;
    checkRknn(rknn_query(context_, RKNN_QUERY_INPUT_ATTR, &inputAttr_, sizeof(inputAttr_)),
              "rknn_query(input_attr)");
    if (inputAttr_.fmt != RKNN_TENSOR_NHWC || inputAttr_.n_dims < 4 || inputAttr_.dims[3] != 3)
    {
        throw std::runtime_error("RKNN 图像输入必须是 NHWC 三通道张量");
    }
    modelHeight_ = static_cast<int>(inputAttr_.dims[1]);
    modelWidth_ = static_cast<int>(inputAttr_.dims[2]);
    inputType_ = inputAttr_.type;
    if (inputType_ != RKNN_TENSOR_INT8 && inputType_ != RKNN_TENSOR_FLOAT16)
    {
        throw std::runtime_error("RKNN 图像输入仅支持 int8 或 float16");
    }

    outputAttrs_.resize(ioCount.n_output);
    outputData_.resize(ioCount.n_output);
    for (std::size_t i = 0; i < outputAttrs_.size(); ++i)
    {
        auto &attr = outputAttrs_[i];
        attr.index = static_cast<std::uint32_t>(i);
        checkRknn(rknn_query(context_, RKNN_QUERY_OUTPUT_ATTR, &attr, sizeof(attr)),
                  "rknn_query(output_attr)");
        if (attr.type != RKNN_TENSOR_INT8 && attr.type != RKNN_TENSOR_FLOAT16 &&
            attr.type != RKNN_TENSOR_FLOAT32)
        {
            throw std::runtime_error("RKNN 输出仅支持 int8、float16 或 float32");
        }
        LOG.info("RKNN output[%zu]: fmt=%d dims=[%u,%u,%u,%u] n_dims=%u elements=%u type=%d",
                 i,
                 static_cast<int>(attr.fmt),
                 attr.dims[0],
                 attr.dims[1],
                 attr.dims[2],
                 attr.dims[3],
                 attr.n_dims,
                 attr.n_elems,
                 static_cast<int>(attr.type));
    }

    LOG.info("RKNN 模型已初始化: %s, input=%dx%d outputs=%zu core=%d",
             modelPath.c_str(), modelWidth_, modelHeight_, outputAttrs_.size(), deviceId);
}

RknnContext::~RknnContext()
{
    releaseResources();
}

void RknnContext::infer(const std::vector<float> &hwcInput,
                        std::vector<InferenceTensor> &outputs)
{
    const auto expected = static_cast<std::size_t>(modelWidth_) * modelHeight_ * 3;
    if (hwcInput.size() != expected)
    {
        throw std::runtime_error("RKNN input tensor size does not match the model");
    }
    inputU8_.resize(expected);
    std::transform(hwcInput.begin(), hwcInput.end(), inputU8_.begin(), [](float value) {
        return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 255.0f));
    });
    setInput(inputU8_);
    runInference();

    outputs.resize(outputCount());
    for (std::size_t i = 0; i < outputCount(); ++i)
    {
        const auto [values, elementCount] = output(i);
        const auto &attr = outputAttr(i);
        auto &tensor = outputs[i];
        tensor.data.assign(values, values + elementCount);
        tensor.dims.assign(attr.dims, attr.dims + attr.n_dims);
        if (attr.n_dims >= 4 && attr.fmt == RKNN_TENSOR_NCHW)
        {
            tensor.layout = TensorLayout::NCHW;
            tensor.channels = attr.dims[1];
            tensor.height = attr.dims[2];
            tensor.width = attr.dims[3];
        }
        else if (attr.n_dims >= 4 && attr.fmt == RKNN_TENSOR_NHWC)
        {
            tensor.layout = TensorLayout::NHWC;
            tensor.height = attr.dims[1];
            tensor.width = attr.dims[2];
            tensor.channels = attr.dims[3];
        }
        else
        {
            tensor.layout = TensorLayout::Unknown;
            tensor.channels = tensor.height = tensor.width = 0;
        }
    }
}

void RknnContext::setInput(const std::vector<std::uint8_t> &data)
{
    const std::size_t expected = static_cast<std::size_t>(modelWidth_) * modelHeight_ * 3;
    if (data.size() != expected)
    {
        throw std::runtime_error("RKNN 输入张量大小与模型不匹配");
    }

    rknn_input input{};
    input.index = 0;
    input.pass_through = 0;
    input.fmt = RKNN_TENSOR_NHWC;
    if (inputType_ == RKNN_TENSOR_FLOAT16)
    {
        inputFp16_.resize(expected);
        for (std::size_t i = 0; i < expected; ++i)
        {
            inputFp16_[i] = floatToFp16(static_cast<float>(data[i]));
        }
        input.buf = inputFp16_.data();
        input.size = static_cast<std::uint32_t>(inputFp16_.size() * sizeof(std::uint16_t));
        input.type = RKNN_TENSOR_FLOAT16;
    }
    else
    {
        input.buf = const_cast<std::uint8_t *>(data.data());
        input.size = static_cast<std::uint32_t>(data.size());
        input.type = RKNN_TENSOR_UINT8;
    }
    checkRknn(rknn_inputs_set(context_, 1, &input), "rknn_inputs_set");
}

void RknnContext::runInference()
{
    checkRknn(rknn_run(context_, nullptr), "rknn_run");
    std::vector<rknn_output> outputs(outputAttrs_.size());
    for (std::size_t i = 0; i < outputs.size(); ++i)
    {
        outputs[i].want_float = 1;
        outputs[i].is_prealloc = 0;
        outputs[i].index = static_cast<std::uint32_t>(i);
    }
    checkRknn(rknn_outputs_get(context_, static_cast<std::uint32_t>(outputs.size()), outputs.data(), nullptr),
              "rknn_outputs_get");

    for (std::size_t i = 0; i < outputs.size(); ++i)
    {
        const auto elementCount = static_cast<std::size_t>(outputAttrs_[i].n_elems);
        if (!outputs[i].buf || outputs[i].size < elementCount * sizeof(float))
        {
            rknn_outputs_release(context_, static_cast<std::uint32_t>(outputs.size()), outputs.data());
            throw std::runtime_error("RKNN 返回了无效的输出缓冲区");
        }
        const auto *values = static_cast<const float *>(outputs[i].buf);
        outputData_[i].assign(values, values + elementCount);
    }
    checkRknn(rknn_outputs_release(context_, static_cast<std::uint32_t>(outputs.size()), outputs.data()),
              "rknn_outputs_release");
}

std::pair<const float *, std::size_t> RknnContext::output(std::size_t index) const
{
    if (index >= outputData_.size())
    {
        throw std::out_of_range("RKNN 输出索引越界");
    }
    return {outputData_[index].data(), outputData_[index].size()};
}

const rknn_tensor_attr &RknnContext::outputAttr(std::size_t index) const
{
    if (index >= outputAttrs_.size())
    {
        throw std::out_of_range("RKNN 输出属性索引越界");
    }
    return outputAttrs_[index];
}

rknn_core_mask RknnContext::coreMask(int deviceId)
{
    static constexpr rknn_core_mask masks[] = {
        RKNN_NPU_CORE_0, RKNN_NPU_CORE_1, RKNN_NPU_CORE_2,
        RKNN_NPU_CORE_0_1, RKNN_NPU_CORE_0_1_2};
    if (deviceId < 0 || deviceId >= static_cast<int>(sizeof(masks) / sizeof(masks[0])))
    {
        deviceId = 0;
    }
    return masks[deviceId];
}

std::uint16_t RknnContext::floatToFp16(float value)
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    const std::uint32_t sign = (bits >> 16) & 0x8000u;
    int exponent = static_cast<int>((bits >> 23) & 0xffu) - 127 + 15;
    std::uint32_t mantissa = bits & 0x7fffffu;
    if (exponent <= 0)
    {
        if (exponent < -10) return static_cast<std::uint16_t>(sign);
        mantissa = (mantissa | 0x800000u) >> static_cast<std::uint32_t>(1 - exponent);
        return static_cast<std::uint16_t>(sign | ((mantissa + 0x1000u) >> 13));
    }
    if (exponent >= 31) return static_cast<std::uint16_t>(sign | 0x7c00u);
    return static_cast<std::uint16_t>(sign | (static_cast<std::uint32_t>(exponent) << 10) |
                                       ((mantissa + 0x1000u) >> 13));
}

void RknnContext::releaseResources()
{
    if (context_ != 0)
    {
        rknn_destroy(context_);
        context_ = 0;
    }
}

} // namespace GryFluxVision
