#include "register_custom_nodes.h"

#include "custom_node.h"
#include "framework/node_library.h"

void registerCustomNodes(GryFlux::NodeRegistry &registry)
{
    using namespace GryFlux::NodeLibrary;

    registerNode<CustomLibrary::ScaleNode>(
        registry,
        Descriptor("custom.Scale", "数值缩放", "自定义")
            .input("value", GryFlux::PortType::Scalar)
            .output("result", GryFlux::PortType::Scalar)
            .floatParam("factor", 1.0, -1000000.0, 1000000.0),
        inputSlot("value"),
        outputSlot("result"),
        param<double>("factor", 1.0));
}
