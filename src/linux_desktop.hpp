// ==============================================================================
// LAIS (Local AI Studio) v3.7.0 - Single-Binary Ubuntu GTK3 + WebKitGTK Host
// (No listening HTTP server; identical local UX to Windows LAIS.exe)
// SPDX-License-Identifier: MIT
// ==============================================================================
#pragma once

#include "common.hpp"

namespace lais {

#ifndef _WIN32
bool can_launch_linux_desktop();
int run_linux_desktop_app(const Config& cfg);
#endif

} // namespace lais
