// Names for the graphics in the machine's memory: a hash of their data.
#pragma once
#include <cstdint>
inline uint64_t hashStart() { return 1469598103934665603ull; }
inline uint64_t hashAdd(uint64_t h, uint32_t v) { return (h ^ v) * 1099511628211ull; }
