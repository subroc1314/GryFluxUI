#include "register_library.h"

#include "framework/node_library_registry.h"
#include "register_nodes.h"

void registerCustomNodeLibrary(GryFlux::NodeLibraryRegistry &library)
{
    registerCustomNodes(library.nodes());
}
