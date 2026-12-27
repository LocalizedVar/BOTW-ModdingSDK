#include "weather.hpp"
#include "proc.hpp"

namespace botw {
namespace {
constexpr uint8_t kWeathers = 9;
uintptr_t World() { return base::Variable<uintptr_t>(game::var_WorldMgr); }
}  // namespace

Weather WeatherNow() {
    const uintptr_t world = World(), parts = world ? Field<uintptr_t>(world, game::WorldMgr_parts) : 0;
    const uintptr_t weather = parts ? Field<uintptr_t>(parts, game::WorldMgr_weather) : 0;
    const uint8_t now = weather ? Field<uint8_t>(weather, game::WeatherMgr_now) : 0xff;
    return now < kWeathers ? static_cast<Weather>(now) : Weather::Unknown;
}

int Climate() {
    const int climate = World() ? Field<int>(World(), game::WorldMgr_climate) : -1;
    return climate >= 0 && climate < 32 ? climate : -1;
}

// What the game's own setWeatherType() does. 1.6.0 has it built into each of its callers.
bool AskForWeather(Weather weather) {
    const uintptr_t world = World();
    if (!world || static_cast<uint8_t>(weather) >= kWeathers || Field<uint8_t>(world, game::WorldMgr_askedByScene)) return false;
    Field<uint8_t>(world, game::WorldMgr_asked) = static_cast<uint8_t>(weather);
    Field<int>(world, game::WorldMgr_askedFrames) = 4;
    return true;
}

}  // namespace botw
