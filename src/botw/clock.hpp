#pragma once
// The time of day. On the game's thread.

namespace botw {

void StartClock();                                         // in ModMain(), any number of times

float Hour();                                              // 0 to 24, 13.5 is half past one. Less than 0: not known yet
// From the next frame on. An hour takes a minute. Only the time changes: it doesn't count as a new day.
// To stop the clock, set the same hour every frame.
// False: not possible. At the beginning of a new game, on the Great Plateau, the game itself doesn't let it get later than 11.
bool SetHour(float hour);
bool ClockRuns();                                          // false: it stands still, as in a talk, a cutscene or a menu
// As if Link had waited until then: if it is earlier than now, it is the next day, with all the game does then.
bool PassTo(float hour);
// Called when Link waits at a fire or sleeps, with the hour he does it until. Not for PassTo(), and not for cutscenes that set the time.
void OnWait(void (*f)(float hour));                        // in ModMain(). Several can listen

}  // namespace botw
