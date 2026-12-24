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
unsigned g_Used = 0;

}  // namespace

bool StartThread(void (*run)(void*), void* with, const char* name) {
    const unsigned i = __atomic_fetch_add(&g_Used, 1u, __ATOMIC_RELAXED);
    const uint32_t rc = i < kMaxThreads ? nn::os::CreateThread(&g_Threads[i], run, with, g_Stacks[i], kStack, kPriority) : ~0u;
    if (rc) {
        Log("thread %s not started (%x)", name, rc);
        return false;
    }
    nn::os::SetThreadName(&g_Threads[i], name);
    nn::os::StartThread(&g_Threads[i]);
    return true;
}

void Sleep(unsigned milliseconds) { nn::os::SleepThread({static_cast<int64_t>(milliseconds) * 1000000}); }

}  // namespace base
