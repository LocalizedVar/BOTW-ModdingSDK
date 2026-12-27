#pragma once
// The weather. On the game's thread. Nothing has to be started.
#include <cstdint>

namespace botw {

// The numbers are the game's.
enum class Weather : uint8_t { Clear, Cloudy, Rain, HeavyRain, Snow, HeavySnow, Thunder, ThunderAndRain, RainInTheSun, Unknown = 0xff };

Weather WeatherNow();                                      // where Link is
// Which part of the world he is in, as far as the weather goes: one of about 20 climates, 0 is the middle of Hyrule. Less than 0: not known.
// Means nothing in shrines.
int Climate();
// For the next few frames: call it every frame for as long as it should stay so. A cutscene that wants its own weather keeps it.
// Clouds and rain come and go slowly, as ever. False: not possible now.
bool AskForWeather(Weather weather);

}  // namespace botw
