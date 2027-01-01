#pragma once
// What is where in the memory of the process.
#include <cstdint>

namespace base {

struct MemoryBlock {          // what svcQueryMemory fills in
    uint64_t start, size;
    uint32_t type, attribute, access, ipcCount, deviceCount, padding;
};
enum Access : uint32_t { kRead = 1, kWrite = 2, kExecute = 4 };

MemoryBlock QueryMemory(uintptr_t at);

}  // namespace base
