#include "register_ascend_context.h"
#include "ascend_context.h"

void registerAscendInferenceContext(GryFlux::ContextRegistry &registry)
{
    registry.registerContext(
        {"inference.ascend", "Ascend ACL 推理", "inference.model", false},
        GryFluxVision::createAscendContexts);
}
