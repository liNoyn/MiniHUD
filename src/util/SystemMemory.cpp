// SPDX-License-Identifier: LGPL-3.0-only
#include "util/SystemMemory.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <psapi.h>

namespace minihud::sys {

std::uint64_t processCommittedBytes() {
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) return 0;
    return static_cast<std::uint64_t>(pmc.PrivateUsage);
}

} // namespace minihud::sys
