#include "clock.hpp"
#include "base/hook.hpp"
#include "base/list.hpp"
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

base::List<void (*)(float)> g_OnWait;
base::Hook<void(uintptr_t, float)> g_PassTo;
void OnPassTo(uintptr_t clock, float time) {
    g_PassTo.original(clock, time);
    for (const auto f : g_OnWait) f(time / kPerHour);
}

bool MaySet(float hour) { return g_Clock && hour >= 0 && hour < 24 && (hour <= 11 || Field<uint8_t>(g_Clock, game::TimeMgr_isFree)); }

}  // namespace

void StartClock() { g_Calc.Set(game::TimeMgr_calc, OnCalc); }

float Hour() { return g_Clock ? Field<float>(g_Clock, game::TimeMgr_time) / kPerHour : -1; }

bool SetHour(float hour) {
    if (!MaySet(hour)) return false;
    Field<float>(g_Clock, game::TimeMgr_next) = hour * kPerHour;
    return true;
}

bool ClockRuns() { return g_Clock && Field<uint8_t>(g_Clock, game::TimeMgr_runs); }

bool PassTo(float hour) {
    if (!MaySet(hour)) return false;
    if (g_PassTo.original) g_PassTo.original(g_Clock, hour * kPerHour);
    else base::Call<void(uintptr_t, float)>(game::TimeMgr_passTo)(g_Clock, hour * kPerHour);
    return true;
}

void OnWait(void (*f)(float hour)) {
    g_OnWait.Add(f);
    g_PassTo.Set(game::TimeMgr_passTo, OnPassTo);
}

}  // namespace botw
