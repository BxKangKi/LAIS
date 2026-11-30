// ==============================================================================
// LAIS (Local AI Studio) v3.7.0 - Single-Binary Windows 11 Mica + WebView2 Host
// SPDX-License-Identifier: MIT
// ==============================================================================
#pragma once

#include "common.hpp"

namespace lais {

#ifdef _WIN32
int run_windows_desktop_app(const Config& cfg);
#endif

} // namespace lais
