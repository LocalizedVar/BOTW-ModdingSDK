#include "thread.hpp"
#include "log.hpp"

// Names exported by the game's SDK (module "sdk").
namespace nn {
struct TimeSpan { int64_t nanoseconds; };
namespace os {
struct alignas(64) ThreadType { uint8_t inside[0x1000]; };  // more than any version needs
uint32_t CreateThread(ThreadType* out, void (*run)(void*), void* with, void* stack, unsigned long stackSize, int priority);
void StartThread(ThreadType* thread);
void SetThreadName(ThreadType* thread, const char* name);
void SleepThread(TimeSpan time);
}  // namespace os
}  // namespace nn

namespace base {
namespace {

constexpr unsigned long kStack = 0x20000;
constexpr int kPriority = 20;                              // 0 to 31, 16 is usual: the game goes first
alignas(0x1000) uint8_t g_Stacks[kMaxThreads][kStack];
nn::os::ThreadType g_Threads[kMaxThreads];
bool g_Used[kMaxThreads] = {};

}  // namespace

bool StartThread(void (*run)(void*), void* with, const char* name) {
    unsigned i = 0;
    for (bool no = false; i < kMaxThreads && !__atomic_compare_exchange_n(&g_Used[i], &no, true, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED); no = false) ++i;
    if (i == kMaxThreads) {
        Log("thread %s not started: there is only room for %u", name, kMaxThreads);
        return false;
    }
    if (const uint32_t rc = nn::os::CreateThread(&g_Threads[i], run, with, g_Stacks[i], kStack, kPriority)) {
        __atomic_store_n(&g_Used[i], false, __ATOMIC_RELEASE);         // it may be tried again
        Log("thread %s not started (%x)", name, rc);
        return false;
    }
    nn::os::SetThreadName(&g_Threads[i], name);
    nn::os::StartThread(&g_Threads[i]);
    return true;
}

void Sleep(unsigned milliseconds) { nn::os::SleepThread({static_cast<int64_t>(milliseconds) * 1000000}); }

}  // namespace base
