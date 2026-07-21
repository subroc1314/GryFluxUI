#include "register_library.h"

#include "framework/node_library_registry.h"
#include "register_rknn_context.h"
#include "register_rknn_node.h"

void registerRknnNodeLibrary(GryFlux::NodeLibraryRegistry &library)
{
    registerRknnSpecializedNodes(library.nodes());
    registerRknnInferenceContext(library.contexts());
    library.addCapability("rknn", "RKNN");
}
