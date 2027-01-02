#pragma once
// The functions and structures of the Wii U's system (Cafe OS) that the SDK uses. Names and layouts: wut (zlib license).
//
// build_tools/wiiu.py reads this file: a function stands below the name of the library it is in. Only functions that stand here can be called. One the
// system doesn't have would give wrong answers without any error.
#include <cstddef>
#include <cstdint>

namespace cafe {

struct alignas(8) Thread { uint8_t inside[0x6a0]; };
struct Mutex { uint32_t inside[0x2c / 4]; };
struct alignas(64) FsClient { uint8_t inside[0x1700]; };
struct alignas(64) FsCommand { uint8_t inside[0xa80]; };
struct FsStat { uint32_t flags, mode, owner, group, size; uint8_t more[0x50]; };
struct FsEntry { FsStat about; char name[256]; };
static_assert(sizeof(FsStat) == 0x64 && sizeof(FsEntry) == 0x164);
inline constexpr uint32_t kIsFolder = 0x80000000;          // of FsStat::flags
inline constexpr int kNotFound = -6, kAllErrors = -1;      // kAllErrors: give every error back to us

namespace gx2 {
struct Surface {
    uint32_t dim, width, height, depth, mips, format, samples, use, imageSize;
    void* image;
    uint32_t mipSize;
    void* mip;
    uint32_t tile, swizzle, alignment, pitch, mipAt[13];
};
static_assert(sizeof(Surface) == 0x74);
struct ColorBuffer { Surface surface; uint32_t mip, slice, slices; void* samples; uint32_t samplesSize, registers[5]; };
struct Texture { Surface surface; uint32_t firstMip, mips, firstSlice, slices, channels, registers[5]; };
static_assert(sizeof(ColorBuffer) == 0x9c && sizeof(Texture) == 0x9c);
struct VertexShader {
    uint32_t resources, primitiveId, outConfig, outCount, outId[10], outControl, semanticClear, semanticCount, semantic[32], stream, reuse, hosReuse;
    uint32_t size;
    const void* program;
    uint32_t mode, counts[12], ringItem, hasStream, strides[4], buffer[4];
};
static_assert(sizeof(VertexShader) == 0x134 && offsetof(VertexShader, size) == 0xd0);
struct PixelShader {
    uint32_t resources, exports, in0, in1, inCount, in[32], mask, control, depth, z;
    uint32_t size;
    const void* program;
    uint32_t mode, counts[10], buffer[4];
};
static_assert(sizeof(PixelShader) == 0xe8 && offsetof(PixelShader, size) == 0xa4);
struct FetchShader { uint32_t type, resources, size; void* program; uint32_t attributes, divisors, divisor[2]; };
struct Attribute { uint32_t location, buffer, offset, format, perInstance, divisor, mask, swap; };
struct Sampler { uint32_t registers[3]; };
}  // namespace gx2

extern "C" {

// library: coreinit
void OSReport(const char* format, ...);
int64_t OSGetSystemTime();                                 // since the start of the console
void DCFlushRange(const void* at, uint32_t size);
void ICInvalidateRange(const void* at, uint32_t size);
uint64_t OSGetAtomic64(const volatile void* at);
uint64_t OSSetAtomic64(volatile void* at, uint64_t to);
int OSCompareAndSwapAtomic64(volatile void* at, uint64_t was, uint64_t to);
int OSCreateThread(Thread* out, int (*run)(int, void*), int count, void* with, void* stackEnd, uint32_t stackSize, int priority, int attributes);
int OSResumeThread(Thread* thread);
int OSJoinThread(Thread* thread, int* result);
void OSSetThreadName(Thread* thread, const char* name);
void OSSleepTicks(int64_t ticks);
void OSYieldThread();
void OSInitMutex(Mutex* mutex);
void OSLockMutex(Mutex* mutex);
void OSUnlockMutex(Mutex* mutex);
void OSFastMutex_Lock(void* mutex);
void OSFastMutex_Unlock(void* mutex);
void OSGetMemBound(int kind, void** start, uint32_t* size);  // 2: the large memory
void* MEMGetBaseHeapHandle(int arena);                     // for the start code, like the next one
void* MEMAllocFromExpHeapEx(void* heap, uint32_t size, int alignment);
int FSInit();
int FSAddClient(FsClient* client, int errors);
void FSInitCmdBlock(FsCommand* command);
int FSBindMount(FsClient* client, FsCommand* command, const char* from, const char* to, int errors);
int FSOpenFile(FsClient* client, FsCommand* command, const char* path, const char* mode, uint32_t* handle, int errors);
int FSCloseFile(FsClient* client, FsCommand* command, uint32_t handle, int errors);
int FSReadFileWithPos(FsClient* client, FsCommand* command, void* to, uint32_t size, uint32_t count, uint32_t at, uint32_t handle, int flags, int errors);
int FSWriteFileWithPos(FsClient* client, FsCommand* command, const void* from, uint32_t size, uint32_t count, uint32_t at, uint32_t handle, int flags,
                       int errors);
int FSFlushFile(FsClient* client, FsCommand* command, uint32_t handle, int errors);
int FSSetPosFile(FsClient* client, FsCommand* command, uint32_t handle, uint32_t at, int errors);
int FSTruncateFile(FsClient* client, FsCommand* command, uint32_t handle, int errors);
int FSGetStatFile(FsClient* client, FsCommand* command, uint32_t handle, FsStat* out, int errors);
int FSGetStat(FsClient* client, FsCommand* command, const char* path, FsStat* out, int errors);
int FSRemove(FsClient* client, FsCommand* command, const char* path, int errors);
int FSRename(FsClient* client, FsCommand* command, const char* from, const char* to, int errors);
int FSMakeDir(FsClient* client, FsCommand* command, const char* path, int errors);
int FSOpenDir(FsClient* client, FsCommand* command, const char* path, uint32_t* handle, int errors);
int FSReadDir(FsClient* client, FsCommand* command, uint32_t handle, FsEntry* out, int errors);
int FSCloseDir(FsClient* client, FsCommand* command, uint32_t handle, int errors);

// library: nn_save
int SAVEOpenFile(FsClient* client, FsCommand* command, uint8_t user, const char* path, const char* mode, uint32_t* handle, int errors);
int SAVEGetStat(FsClient* client, FsCommand* command, uint8_t user, const char* path, FsStat* out, int errors);
int SAVERemove(FsClient* client, FsCommand* command, uint8_t user, const char* path, int errors);
int SAVEFlushQuota(FsClient* client, FsCommand* command, uint8_t user, int errors);

// library: nn_act
uint8_t GetSlotNo__Q2_2nn3actFv();                         // nn::act::GetSlotNo(): which of the console's users plays

// library: vpad
int VPADRead(int channel, void* to, uint32_t count, int* error);

// library: padscore
int KPADReadEx(int channel, void* to, uint32_t count, int* error);

// library: gx2
void GX2CopyColorBufferToScanBuffer(const gx2::ColorBuffer* from, int to);
void GX2Invalidate(int what, const void* at, uint32_t size);
void GX2SetupContextStateEx(void* state, int flags);
void GX2SetContextState(void* state);
void GX2SetColorBuffer(const gx2::ColorBuffer* buffer, int target);
void GX2SetViewport(float x, float y, float width, float height, float near, float far);
void GX2SetScissor(uint32_t x, uint32_t y, uint32_t width, uint32_t height);
void GX2SetDepthOnlyControl(int test, int write, int compare);
void GX2SetCullOnlyControl(int front, int cullFront, int cullBack);
void GX2SetColorControl(int operation, uint8_t blend, int many, int write);
void GX2SetBlendControl(int target, int source, int dest, int combine, int separate, int alphaSource, int alphaDest, int alphaCombine);
void GX2SetTargetChannelMasks(int, int, int, int, int, int, int, int);
void GX2SetShaderModeEx(int mode, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
void GX2SetFetchShader(const gx2::FetchShader* shader);
void GX2SetVertexShader(const gx2::VertexShader* shader);
void GX2SetPixelShader(const gx2::PixelShader* shader);
uint32_t GX2CalcFetchShaderSizeEx(uint32_t count, int type, int mode);
void GX2InitFetchShaderEx(gx2::FetchShader* out, void* program, uint32_t count, const gx2::Attribute* attributes, int type, int mode);
void GX2InitColorBufferRegs(gx2::ColorBuffer* buffer);
void GX2ClearColor(const gx2::ColorBuffer* buffer, float r, float g, float b, float a);
void GX2SwapScanBuffers();
void GX2SetAttribBuffer(uint32_t index, uint32_t size, uint32_t stride, const void* at);
void GX2DrawEx(int primitive, uint32_t count, uint32_t first, uint32_t instances);
void GX2CalcSurfaceSizeAndAlignment(gx2::Surface* surface);
void GX2InitTextureRegs(gx2::Texture* texture);
void GX2InitSampler(gx2::Sampler* sampler, int clamp, int filter);
void GX2SetPixelTexture(const gx2::Texture* texture, uint32_t unit);
void GX2SetPixelSampler(const gx2::Sampler* sampler, uint32_t unit);

}  // extern "C"

}  // namespace cafe
