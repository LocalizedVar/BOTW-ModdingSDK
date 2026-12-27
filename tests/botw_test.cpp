// src/botw on a PC, with a game that is only a piece of memory: turns, whether Link is there, and the numbers of chests.
#include <string_view>
#include <vector>
#include "botw/number_set.hpp"
#include "botw/table.hpp"
#include "botw/world.cpp"

static std::vector<void*> g_Ours;
namespace base::detail {
bool Refuse(uint32_t) { return false; }
bool Redirect(uint32_t, void* to, void*& original) {
    g_Ours.push_back(to);
    original = reinterpret_cast<void*>(+[](void*) {});     // the game's own function does nothing here
    return true;
}
bool ReplaceSlot(uint32_t, void*) { return true; }
}  // namespace base::detail
namespace nn::oe { void FinishStartupLogo() {} }

static void Turns() {
    float worst = 0;
    for (float a = -3.1f; a < 3.1f; a += 0.01f) {
        const float d = botw::TurnOf(botw::Standing(1, 2, 3, a)) - a;
        worst = d > worst ? d : -d > worst ? -d : worst;
    }
    const botw::Matrix far_ = botw::Standing(0, 0, 0, 1 + 20 * 3.14159265f);
    const float d = botw::TurnOf(far_) - 1;
    Check(worst < 0.002f && d < 0.01f && d > -0.01f, "TurnOf undoes Standing");
    Check(botw::TurnOf(botw::Matrix{}) == 0, "no turn in an empty matrix");
}

static void Table() {                                      // {"a": 7, "attackPower": 5, "name": a text}, as in the game's file
    std::vector<uint8_t> f;
    const auto word = [&](uint32_t v) { for (int i = 0; i < 4; ++i) f.push_back(static_cast<uint8_t>(v >> 8 * i)); };
    word(0x00025942); word(16); word(0); word(0);
    word(0xc2 | 3 << 8); word(20); word(22); word(34); word(39);
    for (char c : std::string_view("a\0attackPower\0name\0\0", 20)) f.push_back(static_cast<uint8_t>(c));
    const uint32_t at = static_cast<uint32_t>(f.size());
    word(0xc1 | 3 << 8); word(0 | 0xd1u << 24); word(7); word(1 | 0xd1u << 24); word(5); word(2 | 0xa0u << 24); word(9);
    using namespace botw::table;
    Check(Int(f.data(), at, "a", -1) == 7 && Int(f.data(), at, "attackPower", -1) == 5, "numbers of an actor");
    Check(Int(f.data(), at, "attack", -1) == -1 && Int(f.data(), at, "attackPowerX", -1) == -1 &&
          Int(f.data(), at, "name", -1) == -1 && Int(f.data(), 16, "a", -1) == -1, "no number there");
    Check(Crc32("123456789") == 0xCBF43926, "CRC-32");
    const uint32_t sorted[] = {3, 8, 0x80000000, 0xfffffff0};
    bool all = true;
    for (int i = 0; i < 4; ++i) all = all && Find(sorted, 4, sorted[i]) == i;
    Check(all && Find(sorted, 4, 4) == -1 && Find(sorted, 0, 3) == -1 && Find(sorted, 4, 0xffffffff) == -1, "finds a hash");
}

static void Link() {
    static uint8_t link[0x1000];
    *reinterpret_cast<botw::Matrix*>(link + game::Actor_matrix) = botw::Standing(10, 20, 30, 0);
    const auto frame = [](bool moves) {
        botw::OnCalc(nullptr);
        if (moves) botw::OnLinkMoves(reinterpret_cast<uintptr_t>(link));
    };
    botw::StartWorld();
    botw::StartWorld();
    Check(g_Ours.size() == 2, "StartWorld any number of times");
    botw::Matrix at;
    frame(false);
    Check(!botw::Link(at) && !botw::LinkActor(), "no Link before he has moved");
    frame(true);
    Check(botw::Link(at) && at.X() == 10 && at.Z() == 30 && botw::LinkActor(), "there he is");
    for (int i = 0; i < 8; ++i) frame(false);
    const bool still = botw::Link(at);
    frame(false);
    Check(still && !botw::Link(at), "gone after more than 8 frames without him, however long they take");
    *reinterpret_cast<float*>(link + game::Actor_matrix + 12) = NAN;
    frame(true);
    Check(!botw::Link(at), "a place that is no number is none");
}

static void Numbers() {
    static botw::NumberSet<4096> set;
    bool ok = true;
    for (uint32_t i = 1; i <= 2000; ++i) ok = ok && set.Add(i * 2654435761u) && set.Add(i * 2654435761u);
    Check(ok, "2000 chests at once");
    for (uint32_t i = 1; i <= 2000; ++i) ok = ok && set.Take(i * 2654435761u) && !set.Take(i * 2654435761u);
    Check(ok && !set.Take(12345), "each is there, once");
    for (uint32_t i = 1; i <= 50000; ++i) ok = ok && set.Add(i) && set.Take(i);
    Check(ok, "its places are used again");
    static botw::NumberSet<4> few;
    Check(few.Add(1) && few.Add(2) && few.Add(3) && few.Add(4) && !few.Add(5) &&
          few.Take(2) && few.Add(5) && few.Take(5) && !few.Add(0) && !few.Take(0), "a full one says so");
}

int main() {
    Turns();
    Table();
    Link();
    Numbers();
    return g_Fails != 0;
}
