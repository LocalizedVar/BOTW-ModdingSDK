// src/botw on a PC, with a game that is only a piece of memory: turns, whether Link is there, and the numbers of chests.
#include <vector>
#include "botw/number_set.hpp"
#include "botw/world.cpp"

static std::vector<void*> g_Ours;
namespace base::detail {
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
    Check(few.Add(1) && few.Add(2) && few.Add(3) && few.Add(4) && !few.Add(5) && few.Take(2) && few.Add(5) && few.Take(5) && !few.Add(0) && !few.Take(0), "a full one says so");
}

int main() {
    Turns();
    Link();
    Numbers();
    return g_Fails != 0;
}
