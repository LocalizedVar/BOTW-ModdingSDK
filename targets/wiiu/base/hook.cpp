#include "base/hook.hpp"
#include "base/game_module.hpp"
#include "base/log.hpp"
#include "base/system.hpp"
#include "calls.hpp"
#include "ppc.hpp"

// A hook makes the function's first instruction a jump into a stub among our own code (stubs.S), which calls ours through g_CallOurs. The instruction it
// replaces runs in the same stub, followed by a jump back: that is `original`.
namespace {
constexpr unsigned kStubs = 128, kStubWords = 16, kOriginalAt = 4;
constexpr unsigned kPlaces = 160, kPlaceWords = 28, kMovedAt = 16;
static_assert(kStubs * kStubWords == 2048 && kPlaces * kPlaceWords == 4480);
static_assert(kOriginalAt + base::ppc::kMovedWords <= kStubWords && kMovedAt + base::ppc::kMovedWords <= kPlaceWords);
unsigned g_Used = 0, g_Failed = 0, g_Watched = 0;
}  // namespace
extern "C" {
extern uint32_t g_Stubs[kStubs][kStubWords], g_Places[kPlaces][kPlaceWords];
extern const uint32_t g_CallOurs[], g_SaveAndCall[];
}

namespace base {
namespace {

uint32_t Address(const void* p) { return reinterpret_cast<uint32_t>(p); }
uint32_t Address(void (*p)(Registers&)) { return reinterpret_cast<uint32_t>(p); }

bool Fail(const char* what, uint32_t offset, const char* why) {
    ++g_Failed;
    Log("%s at %x not set: %s", what, offset, why);
    return false;
}

// A stub that calls `ours`; null: none left.
uint32_t* NewStub(const void* ours) {
    if (g_Used >= kStubs) return nullptr;
    uint32_t words[kOriginalAt];
    ppc::Load(words, 12, Address(ours));
    if (!ppc::BranchLow(words[2], Address(g_CallOurs))) return nullptr;
    words[3] = 0x60000000;                                 // nop
    uint32_t* const stub = g_Stubs[g_Used++];
    WriteProtected(Address(stub), words, sizeof(words));
    return stub;
}

}  // namespace

namespace detail {

bool Redirect(uint32_t offset, void* to, void*& original) {
    const uint32_t at = At(offset);
    uint32_t moved[ppc::kMovedWords], jump = 0;
    uint32_t* const stub = NewStub(to);
    if (!stub) return Fail("hook", offset, "no stub left");
    if (!ppc::BranchLow(jump, Address(stub)) ||
        !ppc::MoveInstruction(moved, *reinterpret_cast<const uint32_t*>(at), at, Address(stub + kOriginalAt), false)) {
        --g_Used;
        return Fail("hook", offset, "its first instruction can't be moved");
    }
    WriteProtected(Address(stub + kOriginalAt), moved, sizeof(moved));
    original = stub + kOriginalAt;
    WriteProtected(at, &jump, sizeof(jump));
    return true;
}

bool Refuse(uint32_t offset) { return Fail("hook", offset, "this Hook is in use for another function"); }

// An address the game keeps somewhere, as in a table of functions.
bool ReplaceSlot(uint32_t offset, void* to) {
    if (!game::Has(offset)) return false;
    uint32_t* const stub = NewStub(to);
    if (!stub) return Fail("slot", offset, "no stub left");
    const uint32_t value = Address(stub);
    return WriteProtected(At(offset), &value, sizeof(value));
}

bool ReplaceCallTo(uint32_t offset, void* to) {
    if (!game::Has(offset)) return false;
    const uint32_t at = At(offset);
    if ((*reinterpret_cast<const uint32_t*>(at) & 0xFC000001u) != 0x48000001u) return Fail("call", offset, "there is no call");
    uint32_t* const stub = NewStub(to);
    uint32_t call = 0;
    if (!stub || !ppc::BranchLow(call, Address(stub))) return Fail("call", offset, "no stub left");
    call |= ppc::kCall;
    return WriteProtected(at, &call, sizeof(call));
}

}  // namespace detail

bool WatchPlace(uint32_t offset, void (*ours)(Registers&), uint16_t which) {
    if (!game::Has(offset)) return false;
    static unsigned s_Used = 0;
    static struct { uint32_t offset; void (*ours)(Registers&); uint16_t which; } s_Set[kPlaces];
    for (unsigned i = 0; i < s_Used; ++i) if (s_Set[i].offset == offset && s_Set[i].ours == ours && s_Set[i].which == which) return true;
    if (s_Used >= kPlaces) return Fail("place", offset, "no stub left");
    const uint32_t at = At(offset), stub = Address(g_Places[s_Used]);
    uint32_t words[kPlaceWords], moved[ppc::kMovedWords], jump = 0;
    for (uint32_t& w : words) w = 0x60000000;              // nop
    words[0] = 0x9421FD60;                                 // stwu r1, -672(r1)
    words[1] = 0x90010008;                                 // stw r0, 8(r1)
    words[2] = 0x91810038;                                 // stw r12, 56(r1)
    words[3] = 0x7C0802A6;                                 // mflr r0
    words[4] = 0x90010294;                                 // stw r0, 660(r1)
    ppc::Load(words + 5, 12, Address(ours));
    words[7] = 0x38000000u | which;                        // li r0, which
    if (!ppc::BranchLow(words[8], Address(g_SaveAndCall))) return Fail("place", offset, "our code is too far away");
    words[8] |= ppc::kCall;
    words[9] = 0x80010294;                                 // lwz r0, 660(r1)
    words[10] = 0x7C0803A6;                                // mtlr r0
    words[11] = 0x80010008;                                // lwz r0, 8(r1)
    words[12] = 0x382102A0;                                // addi r1, r1, 672
    if (!ppc::BranchLow(jump, stub) || !ppc::MoveInstruction(moved, *reinterpret_cast<const uint32_t*>(at), at, stub + 4 * kMovedAt, true))
        return Fail("place", offset, "its instruction can't be moved");
    for (unsigned i = 0; i < ppc::kMovedWords; ++i) words[kMovedAt + i] = moved[i];
    WriteProtected(stub, words, sizeof(words));
    WriteProtected(at, &jump, sizeof(jump));
    s_Set[s_Used++] = {offset, ours, which};
    ++g_Watched;
    return true;
}

unsigned HookCount() { return g_Used + g_Watched; }
unsigned HooksFailed() { return g_Failed; }

}  // namespace base
