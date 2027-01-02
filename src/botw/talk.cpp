#include "talk.hpp"
#include <atomic>
#include <cstring>
#include <initializer_list>
#include <new>
#include "base/hook.hpp"
#include "base/log.hpp"
#include "base/thread.hpp"
#include "game/version.hpp"
#include "message_copies.hpp"
#include "proc.hpp"
#include "save_data.hpp"
#include "talk_text.hpp"
#include "text.hpp"
#include "world.hpp"

// The line over the game: it shows a text by the names of its file and label, and we answer for both.
//
// The box belongs to an event, and one can only be started if its flow is loaded. So a conversation of the game is borrowed that always is, from the
// title screen on, and needs nobody to be there: Demo007_1, "Sit by the fire until...". It asks a question, too. While ours is shown:
//   event 6 (its start) -> 28 -> 27 (the camera)    as it is
//   event 27  goes on at 0 instead of 2
//   event 0   says our text and goes on at 1, or without answers at 39
//   event 1   every answer leads to 39, its end
// Everything is as it was once it is over.
namespace botw {
namespace {

constexpr char kFlow[] = "Demo007_1", kFlowTexts[] = "DemoMsg/Demo007_1", kSayTexts[] = "EventFlowMsg/ModSay";
constexpr const char* kLabels[] = {"ModSay0", "ModSay1", "ModTalk", "9711", "9712", "9713", "9714"};
constexpr unsigned kLabelCount = 7, kTalkLabel = 2, kFirstChoice = 3, kMostChoices = 4;
constexpr uint16_t kFirstNumber = 9711;                    // the game's own go up to 5508

TalkText<200> g_Texts[kLabelCount];                        // the screens keep a pointer: one is only written while it isn't shown

#if SWITCH_BUILD
constexpr unsigned kAddressBits = 39;
#elif WIIU_BUILD
constexpr unsigned kAddressBits = 31;
#else
constexpr unsigned kAddressBits = 47;                      // a PC, for the tests
#endif
bool IsAddress(uintptr_t p) { return p >= 0x1000000 && p < uintptr_t{1} << kAddressBits; }

// ---- texts are asked for ----

const TalkText<200>* Find(const char* label) {             // called for every text of the game
    if (!label || (label[0] != 'M' && label[0] != '9')) return nullptr;
    for (unsigned i = 0; i < kLabelCount; ++i) if (!strcmp(label, kLabels[i])) return &g_Texts[i];
    return nullptr;
}

struct Message {                                           // eui::MessageString. The game returns it through a pointer in x8: it has a copy constructor
    const char16_t* text;
    int32_t length;
    Message(const char16_t* t, int32_t n) : text(t), length(n) {}
    Message(const Message& o) : text(o.text), length(o.length) {}
};
#if WIIU_BUILD                                             // there the pointer to the answer is the second argument
base::Hook<void(const void*, Message*, const char*)> FindHook, FindTooHook;
void OnFind(const void* set, Message* out, const char* label) {
    if (const auto* ours = Find(label)) new (out) Message(ours->s, static_cast<int32_t>(ours->n));
    else FindHook.original(set, out, label);
}
constexpr auto OnFindToo = OnFind;                         // there is only one
#else
base::Hook<Message(const void*, const char*)> FindHook, FindTooHook;
Message OnFind(const void* set, const char* label) {
    if (const auto* ours = Find(label)) return Message(ours->s, static_cast<int32_t>(ours->n));
    return FindHook.original(set, label);
}
Message OnFindToo(const void* set, const char* label) {
    if (const auto* ours = Find(label)) return Message(ours->s, static_cast<int32_t>(ours->n));
    return FindTooHook.original(set, label);
}
#endif

// 1.6.0 has no function that finds a text: message_copies.hpp.
MessageCopiesOf<32 * 1024, 2, 32 * 1024> g_Copies;
std::atomic_flag g_Copying = ATOMIC_FLAG_INIT, g_Changing = ATOMIC_FLAG_INIT;
struct Lock {
    std::atomic_flag& held;
    explicit Lock(std::atomic_flag& f) : held(f) {
        for (unsigned tries = 1; held.test_and_set(std::memory_order_acquire); ++tries) if (tries % 1000 == 0) base::Sleep(1);
    }
    ~Lock() { held.clear(std::memory_order_release); }
    Lock(const Lock&) = delete;
};
base::Hook<int(const void*, uint32_t)> SizeHook;
int OnSize(const void* set, uint32_t index) {              // in bytes
    if (!g_Copies.IsOurs(set)) return SizeHook.original(set, index);
    const auto* ours = Find(g_Copies.Label(set, index));
    if (ours) {
        g_Copies.Put(set, index, ours->s, 2 * ours->n);
        return static_cast<int>(2 * ours->n);
    }
    // First its size: another mod may put the text there only then.
    const void* const theirs = reinterpret_cast<const void*>(g_Copies.Original(set));
    const int size = g_Copies.Text(set, index) ? SizeHook.original(theirs, index) : 0;
    if (size > 0) g_Copies.Put(set, index, g_Copies.Text(set, index), static_cast<uint32_t>(size));
    return size;
}

base::Hook<const void*(uintptr_t, const Text*)> SetHook;
const void* OnSet(uintptr_t manager, const Text* name) {
    static constexpr char kOurs = 0;                       // not null: there is such a file
    const char* const file = name ? name->characters : nullptr;
    const bool say = file && !strcmp(file, kSayTexts);
    const void* const set = say ? nullptr : SetHook.original(manager, name);
    if (game::Has(game::MessageSet_findMessage)) return say ? &kOurs : set;
    if (!say && (!set || !file || strcmp(file, kFlowTexts))) return set;
    const Lock lock(g_Copying);
    const void* const copy = g_Copies.Of(reinterpret_cast<uintptr_t>(set), kLabels, kLabelCount);
    if (!copy) base::Log("talk: %s is not what was expected", file);
    return copy ? copy : set;
}

// ---- the line over the game ----

uintptr_t Screen(uint32_t number) {                        // 0: not made yet
    const uintptr_t mgr = base::Variable<uintptr_t>(game::var_ScreenMgr);
    if (!mgr || Field<uint32_t>(mgr, game::ScreenMgr_count) <= number) return 0;
    const uintptr_t list = Field<uintptr_t>(mgr, game::ScreenMgr_screens);
    return list ? Field<uintptr_t>(list, sizeof(uintptr_t) * number) : 0;
}
bool Speaking() {
    const uintptr_t s = Screen(game::kScreenDungeonMessage);
    return s && Field<uint32_t>(s, game::DungeonMessage_state) != game::kDungeonMessageSilent;
}

bool g_Started = false, g_SayWaits = false;
unsigned g_SayTries = 0, g_SayNext = 0;                    // two texts by turns

void ShowLine() {
    if (!g_SayWaits || Speaking()) return;
    const Text file(kSayTexts), label(kLabels[g_SayNext]), none("");
    using T = const Text*;
    if (game::Has(game::kOtherArguments)) base::Call<void(T, T, T, T, int)>(game::UI_openDungeonTitleOrMessage)(&file, &label, &none, &none, 0);
    else base::Call<void(uintptr_t, T, T, T, T, int)>(game::UI_openDungeonTitleOrMessage)(0, &file, &label, &none, &none, 0);
    const bool shown = Speaking();
    if (!shown && ++g_SayTries < 60) return;               // the screen may have to be loaded first
    if (!shown) base::Log("talk: the game doesn't show it");
    g_SayWaits = false;
    g_SayNext ^= 1;
}

// ---- the conversation that is borrowed. Its flow comes and goes on another thread: under g_Changing ----

constexpr uint16_t kEvents = 40, kCamera = 27, kSays = 0, kChoice = 1, kEnd = 39;
constexpr uint16_t kCaseCount = 4, kCases[kCaseCount] = {14, 15, 16, 34};
constexpr unsigned kMostParams = 16;
struct Param { uint8_t type, pad; uint16_t count; uint32_t pad2; uint64_t names, value; };
struct { uint16_t length; char s[32]; } g_Message;         // a text as those files have it
Param g_Param;
uint64_t g_Box[2 + kMostParams], g_WasBox = 0;
uint16_t g_WasCase[kCaseCount], g_WasNext = 0;
uintptr_t g_Chart = 0, g_File = 0;                         // 0: not loaded
bool g_Changed = false;

// An address takes 8 bytes in such a file. Those of the Wii U are 4 long and come first, then 4 unused ones.
uintptr_t Place(uintptr_t object, uint32_t at) { return Field<uintptr_t>(object, at); }
uint64_t Wide(uintptr_t v) {
#if WIIU_BUILD
    return uint64_t{v} << 32;
#else
    return v;
#endif
}
uintptr_t At(unsigned event) { return Place(g_Chart, game::Flowchart_events) + game::Event_size * event; }
uint8_t TypeOf(unsigned event) { return Field<uint8_t>(At(event), game::Event_type); }           // 0: says or does something, 1: a switch
uint16_t& NextOf(unsigned event) { return Field<uint16_t>(At(event), game::Event_next); }
uint64_t& BoxOf(unsigned event) { return Field<uint64_t>(At(event), game::Event_params); }
uint16_t& Case(unsigned i) { return Field<uint16_t>(Place(At(kChoice), game::Event_cases), 8 * i + 4); }

bool IsText(uintptr_t p, const char* s) {
    if (!IsAddress(p)) return false;
    const uint16_t n = Field<uint16_t>(p, 0);
    for (unsigned i = 0; i < n; ++i) if (!s[i] || Field<char>(p, 2 + i) != s[i]) return false;
    return !s[n];
}
int ParamNamed(uintptr_t box, const char* name) {          // -1: none
    if (!IsAddress(box) || Field<uint8_t>(box, 0) != 1) return -1;
    const uintptr_t names = Place(box, 8);
    if (!IsAddress(names)) return -1;
    const uint32_t n = Field<uint32_t>(names, 4);
    if (n > kMostParams || n != Field<uint16_t>(box, 2)) return -1;
    for (uint32_t i = 0; i < n; ++i) if (IsText(Place(names, 0x18 + 0x10 * i + 8), name)) return static_cast<int>(i);
    return -1;
}

bool Expected() {                                          // is it the flow this was written for?
    if (!g_Chart || Field<uint16_t>(g_Chart, game::Flowchart_eventCount) != kEvents || !IsAddress(Place(g_Chart, game::Flowchart_events)))
        return false;
    if (TypeOf(kCamera) || NextOf(kCamera) != 2 || TypeOf(kSays) || NextOf(kSays) != kChoice || TypeOf(kEnd) || NextOf(kEnd) != 0xffff) return false;
    if (TypeOf(kChoice) != 1 || NextOf(kChoice) != kCaseCount || !IsAddress(Place(At(kChoice), game::Event_cases))) return false;
    unsigned seen = 0;                                     // they may be in any order
    for (unsigned i = 0; i < kCaseCount; ++i) for (unsigned k = 0; k < kCaseCount; ++k) if (Case(i) == kCases[k]) seen |= 1u << k;
    return seen == 15;
}
bool Change(bool choices) {
    const Lock lock(g_Changing);
    if (g_Changed || !Expected()) return false;
    const uintptr_t box = Place(At(kSays), game::Event_params);
    const int text = ParamNamed(box, "MessageId");
    if (text < 0) return false;
    unsigned n = 0;
    for (const char* part : {kFlowTexts, ":", kLabels[kTalkLabel]}) for (; *part; ++part) g_Message.s[n++] = *part;
    g_Message.s[n] = 0;
    g_Message.length = static_cast<uint16_t>(n);
    g_Param = {5, 0, 1, 0, 0, Wide(reinterpret_cast<uintptr_t>(&g_Message))};            // 5: a text
    __builtin_memcpy(g_Box, reinterpret_cast<const void*>(box), 0x10 + 8u * Field<uint16_t>(box, 2));
    g_Box[2 + text] = Wide(reinterpret_cast<uintptr_t>(&g_Param));
    g_WasBox = BoxOf(kSays);
    g_WasNext = NextOf(kSays);
    BoxOf(kSays) = Wide(reinterpret_cast<uintptr_t>(g_Box));
    if (!choices) NextOf(kSays) = kEnd;
    NextOf(kCamera) = kSays;
    for (unsigned i = 0; i < kCaseCount; ++i) { g_WasCase[i] = Case(i); Case(i) = kEnd; }
    return g_Changed = true;
}
void PutBackLocked() {
    if (!g_Changed) return;
    BoxOf(kSays) = g_WasBox;
    NextOf(kSays) = g_WasNext;
    NextOf(kCamera) = 2;
    for (unsigned i = 0; i < kCaseCount; ++i) Case(i) = g_WasCase[i];
    g_Changed = false;
}
void PutBack() { const Lock lock(g_Changing); PutBackLocked(); }

base::Hook<void*(void*)> CastHook;                         // makes a loaded flow ready
void* OnCast(void* data) {
    void* const ready = CastHook.original(data);
    const uintptr_t file = reinterpret_cast<uintptr_t>(ready);
    if (!file || __builtin_memcmp(ready, "BFEVFL", 6) != 0) return ready;
    const Lock lock(g_Changing);
    if (file == g_File) { g_Chart = g_File = 0; g_Changed = false; }               // it went without the function below
    const uint16_t count = Field<uint16_t>(file, game::FlowFile_count);
    const uintptr_t list = Place(file, game::FlowFile_list);
    for (unsigned i = 0; IsAddress(list) && i < count && i < 16; ++i) {
        const uintptr_t chart = Place(list, 8 * i);
        if (!IsAddress(chart) || __builtin_memcmp(reinterpret_cast<const void*>(chart), "EVFL", 4) != 0) continue;
        if (IsText(Place(chart, game::Flowchart_name), kFlow)) { g_Chart = chart; g_File = file; g_Changed = false; }
    }
    return ready;
}
base::Hook<void(void*)> UncastHook;                        // before it goes its addresses become offsets again: ours would become nonsense
void OnUncast(void* data) {
    if (const Lock lock(g_Changing); reinterpret_cast<uintptr_t>(data) == g_File) { PutBackLocked(); g_Chart = g_File = 0; }
    UncastHook.original(data);
}

uintptr_t Events() { return base::Variable<uintptr_t>(game::var_EventMgr); }
// The manager's own "one is running" leaves out those that are only a conversation. This is called in every frame of any.
std::atomic<uint32_t> g_EventFrames{0};
base::Hook<void(void*)> PlayerHook;
void OnEventPlayer(void* player) {
    PlayerHook.original(player);
    ++g_EventFrames;
}
bool EventRuns() {                                         // asked once a frame
    static uint32_t s_Frames = 0;
    const uint32_t now = g_EventFrames, was = s_Frames;
    s_Frames = now;
    const uintptr_t m = Events();
    return now != was || (m && Field<uint8_t>(m, game::EventMgr_running));
}

bool StartFlow() {                                         // from its entry of the same name, without an actor
    const uintptr_t mgr = Events();
    if (!mgr) return false;
    alignas(16) uint8_t about[0x200] = {};                 // evt::Metadata
    if (game::Has(game::EventMgr_start)) {
        base::Call<void(void*)>(game::EventMetadata_construct)(about);
        base::Call<void(void*, const char*, const char*, const char*)>(game::EventMetadata_setNames)(about, kFlow, kFlow, "");
        const bool ok = base::Call<bool(uintptr_t, void*, void*, void*)>(game::EventMgr_start)(mgr, about, nullptr, nullptr);
        base::Call<void(void*)>(game::EventMetadata_destruct)(about);
        return ok;
    }
    // What the other versions' function does, as 1.6.0 has it at 0x4b1ab0.
    base::Call<void(void*, const char*, const char*, const char*)>(game::EventMetadata_constructNamed)(about, kFlow, kFlow, "");
    struct { uint64_t room[6]; uint32_t kind; void* about; uintptr_t x3, actor; } args = {};
    args.about = about;
    int result = 0x1ff;
    const bool ok = base::Call<bool(uintptr_t, void*, int*)>(game::EventMgr_startEvent)(mgr, &args, &result);
    if (ok && result != 0x1f4) Field<uint32_t>(mgr, game::EventMgr_state) |= 0x100;
    if (const uintptr_t part = Field<uintptr_t>(reinterpret_cast<uintptr_t>(about), game::EventMetadata_part); IsAddress(part))
        Method<void(uintptr_t)>(part, 8)(part);
    return ok;
}

enum class Stage : uint8_t { Nothing, Waits, Talks };
Stage g_Stage = Stage::Nothing;
unsigned g_Quiet = 0, g_Tries = 0, g_Ran = 0, g_Choices = 0;
void (*g_Answered)(int) = nullptr;
std::atomic<bool> g_OtherSave{false};
void OnSlot(SlotUse use, unsigned) { if (use == SlotUse::Load || use == SlotUse::New) g_OtherSave = true; }

void End(int answer) {
    PutBack();
    g_Stage = Stage::Nothing;
    if (const auto f = g_Answered) f(answer);              // may ask the next one
}
int TakenChoice() {
    const uintptr_t result = base::Variable<uintptr_t>(game::var_DialogResult);
    const int n = result ? Field<int>(result, game::DialogResult_answer) : -1;
    return n >= 0 && n < static_cast<int>(g_Choices) ? n : -1;
}

void Converse() {
    constexpr unsigned kCalm = 20, kMostTries = 40, kNeverBegan = 300, kOver = 8;
    const bool runs = EventRuns();
    if (g_Stage == Stage::Nothing) { g_OtherSave = false; return; }
    if (g_OtherSave.exchange(false)) g_Choices = 0xff;     // nobody is there any more who could answer
    const bool lost = g_Choices == 0xff;
    g_Quiet = runs ? 0 : g_Quiet + 1;
    if (g_Stage == Stage::Waits) {
        if (lost) return End(-1);
        if (!LinkActor()) g_Quiet = 0;
        if (g_Quiet < kCalm) return;
        g_Quiet = 0;
        const bool changed = Change(g_Choices != 0);
        if (changed && StartFlow()) { g_Stage = Stage::Talks; g_Ran = 0; return; }
        PutBack();
        if (changed && ++g_Tries < kMostTries) return;
        base::Log("talk: %s", changed ? "the game doesn't start it" : "the conversation is not what was expected");
        return End(-1);
    }
    g_Ran += runs;
    if (g_Quiet < (g_Ran ? kOver : kNeverBegan)) return;      // not a moment too early: what runs reads the flow
    if (!g_Ran) base::Log("talk: it never began");
    End(!g_Ran || lost ? -1 : g_Choices ? TakenChoice() : 0);
}

void OnEveryFrame() {
    if (LinkActor()) ShowLine();
    Converse();
}

}  // namespace

void StartTalk() {
    g_Started = true;
    StartWorld();
    OnFrame(OnEveryFrame);
    OnSaveSlot(OnSlot);
    CastHook.Set(game::ResEventFlowFile_ResCast, OnCast);
    UncastHook.Set(game::ResEventFlowFile_Unrelocate, OnUncast);
    PlayerHook.Set(game::EventPlayer_handleEventSkip, OnEventPlayer);
    SetHook.Set(game::MessageMgr_getMessageSet, OnSet);
    if (game::Has(game::MessageSet_findMessage)) FindHook.Set(game::MessageSet_findMessage, OnFind);
    if (game::Has(game::MessageSet_findMessageToo)) FindTooHook.Set(game::MessageSet_findMessageToo, OnFindToo);
    if (game::Has(game::MessageSet_textSize)) SizeHook.Set(game::MessageSet_textSize, OnSize);
}

bool Say(const char* text) {
    if (!g_Started || g_SayWaits || !text) return false;
    if (!g_Texts[g_SayNext].Write(text, 43, 3)) base::Log("talk: too long, the end is missing: %s", text);
    g_SayTries = 0;
    return g_SayWaits = true;
}

bool Ask(const char* text, const char* const* answers, unsigned count, void (*answered)(int)) {
    if (!g_Started || g_Stage != Stage::Nothing || count == 1 || count > kMostChoices || !text || (count && !answers)) return false;
    for (unsigned i = 0; i < count; ++i) if (!answers[i]) return false;
    auto& box = g_Texts[kTalkLabel];
    if (!box.Write(text, 40, 3)) base::Log("talk: too long, the end is missing: %s", text);
    for (unsigned i = 0; i < count; ++i)
        if (!g_Texts[kFirstChoice + i].Write(answers[i], 30, 1)) base::Log("talk: an answer is too long, the end is missing: %s", answers[i]);
    if (count && !box.AddChoices(kFirstNumber, count)) {
        base::Log("talk: not asked, there is no room for the answers behind: %s", text);
        return false;
    }
    g_Choices = count;
    g_Answered = answered;
    g_Quiet = g_Tries = 0;
    g_OtherSave = false;
    g_Stage = Stage::Waits;
    return true;
}
bool Asking() { return g_Stage != Stage::Nothing; }

}  // namespace botw
