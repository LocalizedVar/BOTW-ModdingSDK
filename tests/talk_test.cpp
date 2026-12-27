// Talk boxes on a PC: how a text is written, and the conversation that is borrowed, made of memory. talk_test <column>.
#define MOD_VERSIONS "1.9.0"
#include <windows.h>
#undef min
#undef max
#include <string>
#include <utility>
#include "botw/talk.cpp"

using namespace botw;

// ---- the console and the game ----
static uint8_t* g_Memory;
static bool g_LinkThere = true, g_FlowStarts = true;
static uint8_t g_Manager[0x1d400], g_Screens[0x40], g_Result[0x100], g_Low[0x400];
static uintptr_t g_List[0x60];
static std::string g_Answers, g_Said;
namespace base {
void Sleep(unsigned) {}
namespace detail {
bool Refuse(uint32_t) { return false; }
bool Redirect(uint32_t, void*, void*& original) { original = reinterpret_cast<void*>(+[](void* p) { return p; }); return true; }
bool ReplaceSlot(uint32_t, void*) { return true; }
}  // namespace detail
}  // namespace base
namespace botw {
uintptr_t LinkActor() { return g_LinkThere; }
void StartWorld() {}
void OnFrame(void (*)()) {}
void OnSaveSlot(void (*)(SlotUse, unsigned)) {}
}  // namespace botw

static uintptr_t Address(const void* p) { return reinterpret_cast<uintptr_t>(p); }
template <class T> static void Put(void* object, uint32_t at, T value) { memcpy(static_cast<uint8_t*>(object) + at, &value, sizeof(value)); }
template <class F> static void Function(uint32_t at, F* f) {
    if (!game::Has(at)) return;
    const uint8_t code[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    memcpy(g_Memory + at, code, sizeof(code));
    memcpy(g_Memory + at + 2, &f, 8);
}
static void Spoken(const Text* file, const Text* label) {
    const auto* t = Find(label->characters);
    for (unsigned i = 0; t && i < t->n; ++i) g_Said += static_cast<char>(t->s[i]);
    g_Said += !strcmp(file->characters, kSayTexts) ? "." : "?";
    Put(g_Low, game::DungeonMessage_state, 1u);
}

// ---- the conversation ----
struct Name { uint16_t n; char s[40]; };
static Name g_Names[4] = {{9, "Demo007_1"}, {15, "IsWaitAnimation"}, {9, "MessageId"}, {4, "Demo"}};
static uint8_t g_FlowFile[0x100], g_Flow[0x100], g_EventsOf[kEvents * 0x28], g_Dictionary[0x100], g_Case[64], g_Params[0x40];
static uint8_t g_FlowBefore[sizeof(g_EventsOf)], g_CaseBefore[sizeof(g_Case)];
static uintptr_t g_Charts[2];
static void MakeFlow() {
    memcpy(g_FlowFile, "BFEVFL", 6);
    Put(g_FlowFile, game::FlowFile_count, uint16_t{1});
    Put(g_FlowFile, game::FlowFile_list, Address(g_Charts));
    g_Charts[0] = Address(g_Flow);
    memcpy(g_Flow, "EVFL", 4);
    Put(g_Flow, game::Flowchart_eventCount, kEvents);
    Put(g_Flow, game::Flowchart_name, Address(&g_Names[0]));
    Put(g_Flow, game::Flowchart_events, Address(g_EventsOf));
    const auto event = [](unsigned n, uint8_t type, uint16_t next) {
        Put(g_EventsOf, 0x28 * n + game::Event_type, type);
        Put(g_EventsOf, 0x28 * n + game::Event_next, next);
    };
    event(kCamera, 0, 2); event(kSays, 0, 1); event(kChoice, 1, 4); event(kEnd, 0, 0xffff);
    for (unsigned i = 0; i < 4; ++i) Put(g_Case, 8 * i + 4, kCases[3 - i]);
    Put(g_EventsOf, 0x28 * kChoice + game::Event_cases, Address(g_Case));
    Put(g_EventsOf, game::Event_params, Address(g_Params));
    Put(g_Params, 0, uint8_t{1});
    Put(g_Params, 2, uint16_t{2});
    Put(g_Params, 8, Address(g_Dictionary));
    Put(g_Dictionary, 4, 2u);
    Put(g_Dictionary, 0x18 + 0x10 + 8 - 0x10, Address(&g_Names[1]));
    Put(g_Dictionary, 0x18 + 0x10 + 8, Address(&g_Names[2]));
    memcpy(g_FlowBefore, g_EventsOf, sizeof(g_EventsOf));
    memcpy(g_CaseBefore, g_Case, sizeof(g_Case));
}
static bool AsItWas() { return !memcmp(g_FlowBefore, g_EventsOf, sizeof(g_EventsOf)) && !memcmp(g_CaseBefore, g_Case, sizeof(g_Case)); }

static bool g_Conversation = false;                        // runs, but the manager doesn't say so
static void Running(bool on) { g_Conversation = on; }
static void Frames(int n) { while (n--) { if (g_Conversation) OnEventPlayer(nullptr); OnEveryFrame(); } }
static std::string Heard() { return std::exchange(g_Answers, ""); }
static bool AskIt(unsigned count) {
    static constexpr const char* kTexts[] = {"One", "Two", "Three", "Four"};
    return Ask("Which?", kTexts, count, [](int a) { g_Answers += std::to_string(a) + " "; });
}

static std::string Plain(const char* text, unsigned wide, unsigned lines, bool* all = nullptr) {
    static TalkText<64> t;
    const bool ok = t.Write(text, wide, lines);
    if (all) *all = ok;
    std::string s;
    for (unsigned i = 0; i < t.n; ++i) s += t.s[i] == '\n' ? '/' : t.s[i] < 128 ? static_cast<char>(t.s[i]) : '#';
    return t.s[t.n] ? "no end" : s;
}

static void TextTest() {
    bool all = false;
    Check(Plain("one two three", 7, 3, &all) == "one two/three" && all, "a line is broken at a space");
    Check(Plain("one two", 7, 1, &all) == "one two" && all, "one that just fits isn't");
    Check(Plain("one\ntwo", 7, 2, &all) == "one/two" && all, "and at a new line");
    Check(Plain("abcdefghij", 4, 3, &all) == "abcd/efgh/ij" && all, "so is a long word");
    Check(Plain("one two three four", 7, 2, &all) == "one two/three" && !all, "what doesn't fit is left out");
    Check(Plain("a\n", 7, 1, &all) == "a" && all && Plain("", 7, 1, &all).empty() && all, "nothing at the end, and nothing at all");
    Check(Plain("\xc3\xa9t\xc3\xa9 \xe2\x82\xac", 9, 1) == "#t# #" && Plain("\xff\xc3(\x0e\x01", 9, 1) == "??(", "UTF-8, what isn't, and no codes");
    static TalkText<64> t;
    t.Write("\xf0\x9f\x98\x80", 9, 1);
    Check(t.n == 2 && t.s[0] == 0xd83d && t.s[1] == 0xde00, "a letter of two units");
    unsigned longest = 0;
    bool ends = true;
    for (unsigned n = 0; n < 200; ++n) {
        t.Write(std::string(n, 'x').c_str(), 1 + n % 50, 9);
        longest = t.n > longest ? t.n : longest;
        ends = ends && !t.s[t.n];
    }
    Check(longest == 63 && ends, "never more than there is room for");
    t.Write("A?", 9, 1);
    const char16_t want[] = {'A', '?', 0x0e, 1, 5, 8, 9711, 9712, 9713, 0x0200};
    Check(t.AddChoices(9711, 3) && t.n == 10 && !memcmp(t.s, want, sizeof(want)), "the code for three answers");
    Check(!t.AddChoices(9711, 5) && !t.AddChoices(9711, 1), "none for one, or for five");
}

static void AskTest() {
    PlayerHook.original = [](void*) {};
    CastHook.original = [](void* p) { return p; };
    UncastHook.original = [](void*) {};
    Check(!Say("x") && !AskIt(2), "nothing without StartTalk()");
    g_Started = true;
    Check(!AskIt(1) && !AskIt(5), "one answer is no question, and four are the most");
    constexpr const char* kAnswers[] = {"This answer is a little too long to fit", "No", nullptr};
    const std::string wide = "Which" + std::string(190, ' ') + "one?";
    Check(!Ask(wide.c_str(), kAnswers, 2, nullptr) && !Asking(), "nor is there one without room for its answers");
    Check(!Ask(nullptr, kAnswers, 2, nullptr) && !Ask("Which?", nullptr, 2, nullptr) && !Ask("Which?", kAnswers, 3, nullptr) && !Say(nullptr) && !Asking(),
          "null is no text");

    AskIt(2);
    Frames(20);
    Check(Heard() == "-1 " && !Asking(), "the conversation isn't loaded");
    OnCast(g_FlowFile);
    Check(AskIt(3) && !AskIt(2) && Asking(), "one at a time");
    Frames(5);
    g_Manager[game::EventMgr_running] = 1;                 // a cutscene
    Frames(50);
    Check(AsItWas(), "it waits for a cutscene");
    g_Manager[game::EventMgr_running] = 0;
    Frames(20);
    Check(!AsItWas() && NextOf(kCamera) == kSays && NextOf(kSays) == kChoice && Case(0) == kEnd && Case(3) == kEnd &&
          IsText(Field<uintptr_t>(static_cast<uintptr_t>(g_Box[3]), 0x10), "DemoMsg/Demo007_1:ModTalk"), "then the conversation says ours");
    Running(true);
    Frames(100);
    Put(g_Result, game::DialogResult_answer, 1);
    Running(false);
    Frames(7);
    const bool still = !AsItWas() && Heard().empty();
    Frames(2);
    Check(still && AsItWas() && Heard() == "1 " && !Asking(), "the answer, and the conversation is the game's again");

    AskIt(0);
    Frames(21);
    const bool ends = NextOf(kSays) == kEnd;
    Running(true); Frames(9); Running(false); Frames(9);
    Check(ends && AsItWas() && Heard() == "0 ", "a message has no answers");

    AskIt(2);
    Frames(21); Running(true); Frames(9);
    OnUncast(g_FlowFile);
    Check(AsItWas(), "it is given back before it goes");
    OnSlot(SlotUse::Load, 1);
    Running(false); Frames(9);
    Check(Heard() == "-1 " && !Asking(), "another save: nobody answers");
    OnCast(g_FlowFile);
    AskIt(2);
    Frames(3);
    OnSlot(SlotUse::New, 0);
    Frames(1);
    Check(Heard() == "-1 ", "also while it waits");

    g_FlowStarts = false;
    AskIt(2);
    Frames(1000);
    Check(Heard() == "-1 " && AsItWas(), "the game doesn't start it: given up after some tries");
    g_FlowStarts = true;
    AskIt(2);
    Frames(400);
    Check(Heard() == "-1 " && AsItWas(), "nor does it wait for ever");
    g_LinkThere = false;
    AskIt(2);
    Frames(100);
    const bool waits = Asking() && AsItWas();
    g_LinkThere = true;
    Frames(21);
    Check(waits && !AsItWas(), "it waits for Link");
    Running(true); Frames(5); Running(false); Frames(9);
    Put(g_Case, 4, uint16_t{7});
    AskIt(2);
    Heard();
    Frames(30);
    Check(Heard() == "-1 ", "another conversation than it was written for is left alone");
}

static void SayTest() {
    Check(Say("Hello") && !Say("again"), "a line, one at a time");
    Put(g_Low, game::DungeonMessage_state, 1u);            // a monk speaks
    Frames(50);
    const bool waits = g_Said.empty();
    Put(g_Low, game::DungeonMessage_state, game::kDungeonMessageSilent);
    Frames(3);
    Check(waits && g_Said == "Hello.", "after what is said there already, once");
    const char16_t* const first = g_Texts[0].s;
    Check(Say("Bye") && first[0] == 'H', "the text that is shown stays as it is");
    const Text other("ActorType/Item"), ours(kSayTexts);
    SetHook.original = [](uintptr_t, const Text* n) { return static_cast<const void*>(n); };
    Check(OnSet(0, &other) == &other && OnSet(0, &ours) && OnSet(0, &ours) != &ours, "our file is there, and others are the game's");
    Check(!Find("Item_Fruit_A_Name") && !Find("Mod") && !Find("9715") && !Find(nullptr) && Find("9714"), "only our labels");
}

int main(int count, char** args) {
    game::g_Column = static_cast<game::Column>(count > 1 ? args[1][0] - '0' : 0);
    setvbuf(stdout, nullptr, _IONBF, 0);
    g_Memory = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x3000000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    base::g_Main = Address(g_Memory);
    static uint8_t s_Slots[0x100];
    Put(g_Memory, game::slot_SafeStringVtable, Address(s_Slots));
    Put(g_Memory, game::var_EventMgr, Address(g_Manager));
    Put(g_Memory, game::var_ScreenMgr, Address(g_Screens));
    Put(g_Screens, game::ScreenMgr_count, 0x60u);
    Put(g_Screens, game::ScreenMgr_screens, Address(g_List));
    Put(g_Memory, game::var_DialogResult, Address(g_Result));
    g_List[game::kScreenDungeonMessage] = Address(g_Low);
    Put(g_Low, game::DungeonMessage_state, game::kDungeonMessageSilent);
    Function(game::EventMetadata_construct, +[](void*) {});
    Function(game::EventMetadata_setNames, +[](void*, const char*, const char*, const char*) {});
    Function(game::EventMetadata_destruct, +[](void*) {});
    Function(game::EventMetadata_constructNamed, +[](void*, const char*, const char*, const char*) {});
    Function(game::EventMgr_start, +[](uintptr_t, void*, void*, void*) { return g_FlowStarts; });
    Function(game::EventMgr_startEvent, +[](uintptr_t, void*, int*) { return g_FlowStarts; });
    const uint32_t show = game::UI_openDungeonTitleOrMessage;
    if (game::g_Column == game::k160) Function(show, +[](const Text* f, const Text* l, const Text*, const Text*, int) { Spoken(f, l); });
    else Function(show, +[](uintptr_t, const Text* f, const Text* l, const Text*, const Text*, int) { Spoken(f, l); });
    MakeFlow();
    TextTest();
    AskTest();
    SayTest();
    return g_Fails != 0;
}
