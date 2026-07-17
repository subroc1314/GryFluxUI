/*************************************************************************************************************************
 * Copyright 2025 Grifcc & Sunhaihua1
 *
 * GryFlux Framework - Profiling Build Config
 *************************************************************************************************************************/
#pragma once

#if !defined(GRYFLUX_BUILD_PROFILING)
#define GRYFLUX_BUILD_PROFILING 0
#endif

namespace GryFlux
{
    namespace Profiling
    {
        // Build-time capability switch. When compiled in, collection still starts disabled
        // and can be toggled at runtime through Profiling::setEnabled().
        inline constexpr bool kBuildProfiling = (GRYFLUX_BUILD_PROFILING != 0);
    } // namespace Profiling
} // namespace GryFlux
