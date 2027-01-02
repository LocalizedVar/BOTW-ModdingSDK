// The game draws each picture into a buffer of its own and then has it copied to the one that is shown: for the TV, and for the GamePad.
// Our drawing goes in right before that copy. The game sets everything up again for its next picture, so nothing has to be put back.
// Before its first one, while botw::HoldStart() makes it wait, there is no such buffer: then we draw into one of ours.
#include "base/screen.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "cafe.hpp"
#include "calls.hpp"
#include "game/addresses.hpp"
#include "shader_data.hpp"

namespace base::screen {
namespace {

using namespace cafe;
using namespace cafe::gx2;

constexpr unsigned kTurns = 4;                                 // pictures that may still be on their way to the screen
constexpr size_t kTurnSize = 1u << 20;                         // 4,369 rectangles each
constexpr size_t kPixels = kTextureWidth * kTextureHeight * 4;
constexpr unsigned kMaxParts = 64;
enum { kTv = 1, kGamePad = 4 };                                // where the game's copy goes to
enum { kForVertices = 0x41, kForTexture = 0x42, kForShader = 0x48 };           // GX2Invalidate: also brings memory up to date with the processor

alignas(4096) uint8_t g_Vertices[kTurns * kTurnSize];
alignas(4096) uint8_t g_TextureMemory[kPixels];
alignas(256) uint8_t g_State[0xa100], g_Code[2][256], g_FetchCode[256];
alignas(4096) uint8_t g_Scratch[kScratchSize];
alignas(4096) uint8_t g_EarlyPixels[4u << 20];

VertexShader g_VertexShader;
PixelShader g_PixelShader;
FetchShader g_FetchShader;
Texture g_Texture;
Sampler g_Sampler;

constexpr unsigned kMaxFunctions = 8;
FrameFunction g_Frame[kMaxFunctions];
ReadyFunction g_Ready[kMaxFunctions];
unsigned g_FrameCount = 0, g_ReadyCount = 0, g_ReadyDone = 0;

enum class Stage { New, Works, Broken };
Stage g_Stage = Stage::New;
bool g_HasTexture = false, g_Drawing = false, g_GameDraws = false;
unsigned g_Turn = 0;
size_t g_Used = 0;
// What was drawn for the TV: the GamePad gets the same. Where it starts among the vertices, and how many.
struct Part { uint32_t at, count; } g_Parts[kMaxParts];
unsigned g_PartCount = 0;

void SetShaders() {
    static_assert(sizeof(shader::kVertexCode) <= sizeof(g_Code[0]) && sizeof(shader::kPixelCode) <= sizeof(g_Code[1]));
    __builtin_memcpy(g_Code[0], shader::kVertexCode, sizeof(shader::kVertexCode));
    __builtin_memcpy(g_Code[1], shader::kPixelCode, sizeof(shader::kPixelCode));
    GX2Invalidate(kForShader, g_Code, sizeof(g_Code));

    VertexShader& v = g_VertexShader;
    v.resources = 4 | 1u << 8;                                 // registers, and how deep calls go
    v.outConfig = 1u << 1;                                     // two parameters
    v.outCount = 1;
    for (uint32_t& i : v.outId) i = ~0u;
    v.outId[0] = 0xFFFF0100;
    v.semanticClear = ~7u;
    v.semanticCount = 3;
    for (uint32_t& s : v.semantic) s = 0xFF;
    for (unsigned i = 0; i < 3; ++i) v.semantic[i] = i;
    v.reuse = 14;
    v.hosReuse = 16;
    v.size = sizeof(shader::kVertexCode);
    v.program = g_Code[0];

    PixelShader& p = g_PixelShader;
    p.resources = 2;
    p.exports = 2;
    p.in0 = 2 | 1u << 28;
    p.inCount = 2;
    p.in[0] = 0x100;
    p.in[1] = 0x101;
    p.mask = 15;
    p.control = 1;
    p.depth = 1u << 4;
    p.size = sizeof(shader::kPixelCode);
    p.program = g_Code[1];
}

// Returns what went wrong, or null.
const char* SetUp() {
    SetShaders();
    constexpr uint32_t kFloat4 = 0x813, kFloat2 = 0x80d, kAll = 0x00010203, kTwo = 0x00010405, kSwap = 3;
    constexpr Attribute kAttributes[3] = {
        {0, 0, offsetof(Vertex, x), kFloat4, 0, 0, kAll, kSwap}, {1, 0, offsetof(Vertex, u), kFloat2, 0, 0, kTwo, kSwap},
        {2, 0, offsetof(Vertex, r), kFloat4, 0, 0, kAll, kSwap}};
    if (GX2CalcFetchShaderSizeEx(3, 0, 0) > sizeof(g_FetchCode)) return "the fetch shader's size";
    GX2InitFetchShaderEx(&g_FetchShader, g_FetchCode, 3, kAttributes, 0, 0);
    GX2Invalidate(kForShader, g_FetchCode, sizeof(g_FetchCode));

    Surface& s = g_Texture.surface;
    s.dim = 1;                                                 // flat
    s.width = kTextureWidth;
    s.height = kTextureHeight;
    s.depth = s.mips = 1;
    s.format = 0x1a;                                           // r, g, b, a of 8 bits
    s.use = 1;                                                 // a texture
    s.tile = 1;                                                // in plain rows, written by us
    GX2CalcSurfaceSizeAndAlignment(&s);
    if (s.imageSize != kPixels || s.pitch != kTextureWidth || s.alignment > 4096) return "the texture's size";
    s.image = g_TextureMemory;
    g_Texture.mips = g_Texture.slices = 1;
    g_Texture.channels = kAll;
    GX2InitTextureRegs(&g_Texture);
    GX2Invalidate(kForTexture, g_TextureMemory, kPixels);
    GX2InitSampler(&g_Sampler, 2, 1);                          // stops at the edge, smooth

    GX2SetupContextStateEx(g_State, 1);
    return nullptr;
}

void Prepare(const ColorBuffer* to) {
    const uint32_t width = to->surface.width, height = to->surface.height;
    GX2SetContextState(g_State);
    GX2SetColorBuffer(to, 0);
    GX2SetViewport(0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1);
    GX2SetScissor(0, 0, width, height);
    GX2SetDepthOnlyControl(0, 0, 7);
    GX2SetCullOnlyControl(0, 0, 0);
    GX2SetColorControl(0xCC, 1, 0, 1);
    constexpr int kOne = 1, kSourceAlpha = 4, kOneMinusSourceAlpha = 5, kAdd = 0;
    GX2SetBlendControl(0, kSourceAlpha, kOneMinusSourceAlpha, kAdd, 1, kOne, kOneMinusSourceAlpha, kAdd);
    GX2SetTargetChannelMasks(15, 0, 0, 0, 0, 0, 0, 0);
    GX2SetShaderModeEx(0, 0x30, 0x40, 0, 0, 0xc8, 0xc0);
    GX2SetFetchShader(&g_FetchShader);
    GX2SetVertexShader(&g_VertexShader);
    GX2SetPixelShader(&g_PixelShader);
    GX2SetPixelTexture(&g_Texture, 0);
    GX2SetPixelSampler(&g_Sampler, 0);
}

void DrawPart(const Part& p) {
    constexpr int kTriangles = 4;
    GX2SetAttribBuffer(0, p.count * sizeof(Vertex), sizeof(Vertex), g_Vertices + p.at);
    GX2DrawEx(kTriangles, p.count, 0, 1);
}

void DrawPicture(const ColorBuffer* to) {
    if (g_Stage == Stage::Broken) return;
    if (g_Stage == Stage::New) {
        const char* wrong = SetUp();
        g_Stage = wrong ? Stage::Broken : Stage::Works;
        Log("drawing %s%s (%u x %u)", wrong ? "can't be set up: " : "is ready", wrong ? wrong : "", to->surface.width, to->surface.height);
        if (wrong) return;
    }
    while (g_ReadyDone < __atomic_load_n(&g_ReadyCount, __ATOMIC_ACQUIRE)) g_Ready[g_ReadyDone++]();
    Prepare(to);
    g_Turn = (g_Turn + 1) % kTurns;
    g_Used = 0;
    g_PartCount = 0;
    g_Drawing = true;
    const Size size{static_cast<int>(to->surface.width), static_cast<int>(to->surface.height)};
    for (unsigned i = 0; i < __atomic_load_n(&g_FrameCount, __ATOMIC_ACQUIRE); ++i) g_Frame[i](size);
    g_Drawing = false;
}

void OnCopyToScreen(const ColorBuffer* from, int to) {
    if (to == kTv) DrawPicture(from);
    else if (to == kGamePad && g_PartCount) {
        Prepare(from);
        for (unsigned i = 0; i < g_PartCount; ++i) DrawPart(g_Parts[i]);
    }
    g_GameDraws = true;
    GX2CopyColorBufferToScanBuffer(from, to);
}

void OnSwap() {
    static ColorBuffer s_Early;
    static enum { kNew, kWorks, kTooBig } s_How = kNew;
    if (!g_GameDraws && s_How == kNew) {
        Surface& s = s_Early.surface;
        s.dim = 1;
        s.width = 1280;
        s.height = 720;
        s.depth = s.mips = s_Early.slices = 1;
        s.format = 0x1a;                                       // r, g, b, a of 8 bits
        s.use = 2;                                             // to draw into
        GX2CalcSurfaceSizeAndAlignment(&s);
        s.image = g_EarlyPixels;
        s_How = s.imageSize <= sizeof(g_EarlyPixels) && s.alignment <= 4096 ? kWorks : kTooBig;
        GX2InitColorBufferRegs(&s_Early);
        GX2Invalidate(kForTexture, g_EarlyPixels, sizeof(g_EarlyPixels));
    }
    if (!g_GameDraws && s_How == kWorks) {
        GX2ClearColor(&s_Early, 0, 0, 0, 1);
        DrawPicture(&s_Early);
        GX2CopyColorBufferToScanBuffer(&s_Early, kTv);
        GX2CopyColorBufferToScanBuffer(&s_Early, kGamePad);
    }
    GX2SwapScanBuffers();
}

}  // namespace

void Start() {
    static bool s_Done = false;
    if (s_Done) return;
    s_Done = true;
    ReplaceCall(game::call_CopyToScreen1, OnCopyToScreen);
    ReplaceCall(game::call_CopyToScreen2, OnCopyToScreen);
    ReplaceCall(game::call_Swap, OnSwap);
}

void OnReady(ReadyFunction f) {
    if (!f) return;
    if (g_ReadyCount >= kMaxFunctions) {
        Log("OnReady: no room");
        return;
    }
    g_Ready[g_ReadyCount] = f;
    __atomic_store_n(&g_ReadyCount, g_ReadyCount + 1, __ATOMIC_RELEASE);       // the drawing thread may be looking
}
void OnFrame(FrameFunction f) {
    if (!f) return;
    if (g_FrameCount >= kMaxFunctions) {
        Log("OnFrame: no room");
        return;
    }
    g_Frame[g_FrameCount] = f;
    __atomic_store_n(&g_FrameCount, g_FrameCount + 1, __ATOMIC_RELEASE);
}

void Draw(const Vertex* vertices, unsigned count) {
    if (!g_Drawing || g_PartCount >= kMaxParts) return;
    const unsigned room = static_cast<unsigned>((kTurnSize - g_Used) / sizeof(Vertex));
    if (count > room) count = room;
    count -= count % 3;
    if (!count) return;
    const Part p{static_cast<uint32_t>(g_Turn * kTurnSize + g_Used), count};
    const size_t size = count * sizeof(Vertex);
    __builtin_memcpy(g_Vertices + p.at, vertices, size);
    GX2Invalidate(kForVertices, g_Vertices + p.at, size);
    g_Parts[g_PartCount++] = p;
    DrawPart(p);
    g_Used = (g_Used + size + 63) & ~size_t{63};
}

bool SetTexture(const uint8_t* pixels) {
    if (g_Stage == Stage::Broken) return false;
    __builtin_memcpy(g_TextureMemory, pixels, sizeof(g_TextureMemory));
    GX2Invalidate(kForTexture, g_TextureMemory, sizeof(g_TextureMemory));
    g_HasTexture = true;
    return true;
}
bool ChangeTexture(unsigned x, unsigned y, unsigned width, unsigned height, const uint8_t* pixels) {
    if (!g_HasTexture || width > kTextureWidth || height > kTextureHeight) return false;
    if (x > kTextureWidth - width || y > kTextureHeight - height) return false;
    for (unsigned row = 0; row < height; ++row)
        __builtin_memcpy(g_TextureMemory + ((y + row) * kTextureWidth + x) * 4, pixels + row * width * 4, width * 4);
    GX2Invalidate(kForTexture, g_TextureMemory + y * kTextureWidth * 4, height * kTextureWidth * 4);
    return true;
}
bool HasTexture() { return g_HasTexture; }

uint8_t* Scratch() { return g_Scratch; }

}  // namespace base::screen
