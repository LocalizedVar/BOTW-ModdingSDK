#include "clock.hpp"
#include "base/hook.hpp"
#include "proc.hpp"

namespace botw {
namespace {

constexpr float kPerHour = 15;                             // the game counts to 360 in a day
uintptr_t g_Clock = 0;
base::Hook<void(uintptr_t)> g_Calc;
void OnCalc(uintptr_t clock) {
    g_Clock = clock;
    g_Calc.original(clock);
}

}  // namespace

void StartClock() { g_Calc.Set(game::TimeMgr_calc, OnCalc); }

float Hour() { return g_Clock ? Field<float>(g_Clock, game::TimeMgr_time) / kPerHour : -1; }

bool SetHour(float hour) {
    if (!g_Clock || !(hour >= 0 && hour < 24) || (hour > 11 && !Field<uint8_t>(g_Clock, game::TimeMgr_isFree))) return false;
    Field<float>(g_Clock, game::TimeMgr_next) = hour * kPerHour;
    return true;
}

}  // namespace botw
