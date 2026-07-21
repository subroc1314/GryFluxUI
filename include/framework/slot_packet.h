#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 槽位数据包
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 根据已编译图的端口需求分配类型化数据包存储。
 *************************************************************************************************************************/

#include "framework/data_packet.h"
#include <any>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#ifdef GRYFLUX_HAS_OPENCV
#include <opencv2/core.hpp>
#endif

namespace GryFlux
{

struct SlotCounts
{
    // 槽位数量由图编译器一次性决定，并被每个数据包复用。
    size_t images = 0;
    size_t tensors = 0;
    size_t detections = 0;
    size_t tracks = 0;
    size_t metadata = 0;
    size_t scalars = 0;
};

class SlotPacket : public DataPacket
{
public:
    explicit SlotPacket(uint64_t idx, SlotCounts counts = {});

    uint64_t getIdx() const override
    {
        return idx_;
    }

#ifdef GRYFLUX_HAS_OPENCV
    cv::Mat &image(size_t idx);
    const cv::Mat &image(size_t idx) const;
#endif

    std::vector<float> &tensor(size_t idx);
    const std::vector<float> &tensor(size_t idx) const;

    std::vector<float> &detections(size_t idx);
    const std::vector<float> &detections(size_t idx) const;

    std::vector<float> &tracks(size_t idx);
    const std::vector<float> &tracks(size_t idx) const;

    std::unordered_map<std::string, std::string> &metadata(size_t idx);
    const std::unordered_map<std::string, std::string> &metadata(size_t idx) const;

    double &scalar(size_t idx);
    const double &scalar(size_t idx) const;

    const SlotCounts &slotCounts() const
    {
        return counts_;
    }

private:
    template<typename T>
    static T &checkedAt(std::vector<T> &values, size_t idx, const char *slotName)
    {
        // 边界检查能把错误槽位访问转成清晰的运行时错误。
        if (idx >= values.size())
        {
            throw std::runtime_error(std::string("Slot index out of range for ") + slotName);
        }
        return values[idx];
    }

    template<typename T>
    static const T &checkedAt(const std::vector<T> &values, size_t idx, const char *slotName)
    {
        if (idx >= values.size())
        {
            throw std::runtime_error(std::string("Slot index out of range for ") + slotName);
        }
        return values[idx];
    }

    uint64_t idx_ = 0;
    SlotCounts counts_;

    // 图像值使用类型擦除，使 SlotPacket 的布局不受可选 OpenCV 编译宏影响。
    std::vector<std::any> images_;
    std::vector<std::vector<float>> tensors_;
    std::vector<std::vector<float>> detections_;
    std::vector<std::vector<float>> tracks_;
    std::vector<std::unordered_map<std::string, std::string>> metadata_;
    std::vector<double> scalars_;
};

} // 命名空间 GryFlux
