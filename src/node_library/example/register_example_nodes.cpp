/*************************************************************************************************************************
 * GryFluxUI - 示例节点注册
 * Copyright (c) 2026 subroc1314. See project LICENSE.
 *************************************************************************************************************************/

#include "register_example_nodes.h"
#include "nodes/custom_nodes.h"
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{

int getDelayMs(const GryFlux::NodeBuildContext &ctx)
{
    return static_cast<int>(ctx.params().getOr<int64_t>("delay_ms", 0));
}

GryFlux::PortDesc anyInput(const std::string &name)
{
    return GryFlux::PortDesc{name, GryFlux::PortType::Any, false};
}

GryFlux::PortDesc anyOutput(const std::string &name)
{
    return GryFlux::PortDesc{name, GryFlux::PortType::Any, false};
}

GryFlux::ParamDesc delayParam()
{
    GryFlux::ParamDesc desc;
    desc.name = "delay_ms";
    desc.type = GryFlux::ParamType::Int;
    desc.defaultValue = static_cast<int64_t>(0);
    desc.hasDefault = true;
    desc.minValue = 0.0;
    desc.maxValue = 10000.0;
    desc.hasRange = true;
    return desc;
}

GryFlux::NodeDescriptor descriptor(const std::string &type,
                                   const std::string &displayName,
                                   std::vector<GryFlux::PortDesc> inputs,
                                   std::vector<GryFlux::PortDesc> outputs,
                                   const std::string &contextContract = "",
                                   bool hasDelay = false)
{
    GryFlux::NodeDescriptor desc;
    desc.type = type;
    desc.displayName = displayName;
    desc.category = "Example";
    desc.contextContract = contextContract;
    desc.inputs = std::move(inputs);
    desc.outputs = std::move(outputs);
    if (hasDelay)
    {
        desc.params.push_back(delayParam());
    }
    return desc;
}

} // 匿名命名空间

void registerExampleNodes(GryFlux::NodeRegistry &registry)
{
    // 描述是 UI 合约，工厂是运行时实现。
    registry.registerNode(
        descriptor("example.Input", "Input", {}, {anyOutput("out")}, "", true),
        [](const GryFlux::NodeBuildContext &ctx) {
            return std::make_shared<PipelineNodes::InputNode>(getDelayMs(ctx));
        });

    registry.registerNode(
        descriptor("example.BMulConst", "B Mul Const", {anyInput("in")}, {anyOutput("out")}, "example.multiplier"),
        [](const GryFlux::NodeBuildContext &) {
            return std::make_shared<PipelineNodes::BMulConstNode>();
        });

    registry.registerNode(
        descriptor("example.CSubConst", "C Sub Const", {anyInput("in")}, {anyOutput("out")}, "", true),
        [](const GryFlux::NodeBuildContext &ctx) {
            return std::make_shared<PipelineNodes::CSubConstNode>(getDelayMs(ctx));
        });

    registry.registerNode(
        descriptor("example.DMulConst", "D Mul Const", {anyInput("in")}, {anyOutput("out")}, "example.multiplier"),
        [](const GryFlux::NodeBuildContext &) {
            return std::make_shared<PipelineNodes::DMulConstNode>();
        });

    registry.registerNode(
        descriptor("example.EDivConst", "E Div Const", {anyInput("in")}, {anyOutput("out")}, "", true),
        [](const GryFlux::NodeBuildContext &ctx) {
            return std::make_shared<PipelineNodes::EDivConstNode>(getDelayMs(ctx));
        });

    registry.registerNode(
        descriptor("example.FMulConst", "F Mul Const", {anyInput("in")}, {anyOutput("out")}, "example.multiplier"),
        [](const GryFlux::NodeBuildContext &) {
            return std::make_shared<PipelineNodes::FMulConstNode>();
        });

    registry.registerNode(
        descriptor("example.GAdd", "G Add", {anyInput("b"), anyInput("c"), anyInput("d")}, {anyOutput("out")}, "example.adder"),
        [](const GryFlux::NodeBuildContext &) {
            return std::make_shared<PipelineNodes::GAddNode>();
        });

    registry.registerNode(
        descriptor("example.HAdd", "H Add", {anyInput("e"), anyInput("f"), anyInput("g")}, {anyOutput("out")}, "example.adder"),
        [](const GryFlux::NodeBuildContext &) {
            return std::make_shared<PipelineNodes::HAddNode>();
        });

    registry.registerNode(
        descriptor("example.IAdd", "I Add", {anyInput("h"), anyInput("d")}, {anyOutput("out")}, "example.adder"),
        [](const GryFlux::NodeBuildContext &) {
            return std::make_shared<PipelineNodes::IAddNode>();
        });

    registry.registerNode(
        descriptor("example.Output", "Output", {anyInput("in")}, {}, "", true),
        [](const GryFlux::NodeBuildContext &ctx) {
            return std::make_shared<PipelineNodes::OutputNode>(getDelayMs(ctx));
        });
}
