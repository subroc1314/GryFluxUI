#include "register_library.h"

#include "framework/node_library_registry.h"
#include "register_ascend_context.h"

void registerAscendNodeLibrary(GryFlux::NodeLibraryRegistry &library)
{
    registerAscendInferenceContext(library.contexts());
    library.addCapability("ascend", "Ascend ACL");
}
