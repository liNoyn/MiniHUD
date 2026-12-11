// SPDX-License-Identifier: LGPL-3.0-only
#pragma once

#include <cstdint>

namespace minihud::sys {

// Private committed memory of the game process ("Allocated" in the memory line).
[[nodiscard]] std::uint64_t processCommittedBytes();

} // namespace minihud::sys
