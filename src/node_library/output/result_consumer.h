#pragma once

#include "framework/data_consumer.h"

#include <cstddef>

namespace GryFluxVision
{

class ResultConsumer : public GryFlux::DataConsumer
{
public:
    virtual std::size_t written() const = 0;
    virtual std::size_t failed() const = 0;
};

} // namespace GryFluxVision
