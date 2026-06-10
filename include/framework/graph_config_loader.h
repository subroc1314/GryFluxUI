#pragma once

/*************************************************************************************************************************
 * GryFluxUI - 图配置加载器
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *
 * 加载 GryFluxUI 生成的图配置格式。
 *************************************************************************************************************************/

#include "framework/graph/graph_config.h"
#include <cstddef>
#include <stdexcept>
#include <string>

namespace GryFlux
{

class GraphConfigException : public std::runtime_error
{
public:
    // 报告语义字段名，或底层配置文本字节偏移。
    GraphConfigException(std::string code, std::string message, std::string fieldName = std::string());
    GraphConfigException(std::string code, std::string message, size_t byteOffset);

    const std::string &code() const noexcept { return code_; }
    const std::string &fieldName() const noexcept { return fieldName_; }
    bool hasByteOffset() const noexcept { return hasByteOffset_; }
    size_t byteOffset() const noexcept { return byteOffset_; }

private:
    std::string code_;
    std::string fieldName_;
    size_t byteOffset_ = 0;
    bool hasByteOffset_ = false;
};

class GraphConfigLoader
{
public:
    // 文件和字符串入口共用解析器，保证界面和接口行为一致。
    static GraphConfig loadJsonFile(const std::string &filePath);
    static GraphConfig loadJsonString(const std::string &content);
};

} // 命名空间 GryFlux
