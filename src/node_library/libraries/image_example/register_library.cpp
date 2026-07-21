#include "register_library.h"

#include "framework/node_library_registry.h"
#include "custom_image_nodes.h"
#include "image_example_nodes.h"

void registerImageExampleNodeLibrary(GryFlux::NodeLibraryRegistry &library)
{
    registerImageExampleNodes(library.nodes());
    registerCustomImageNodes(library.nodes());
    library.addCapability("opencv", "OpenCV");
}
