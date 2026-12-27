#pragma once
// The game's own words for a mod: a message or a question in the box people talk in, and a line over the game, as a shrine's monk speaks.
//
//   constexpr const char* kAnswers[] = {"Yes, please", "No"};
//   botw::Ask("Shall it rain?", kAnswers, 2, [](int answer) { if (answer == 0) ...; });
//
// Texts are UTF-8 and are copied. They are broken into lines at spaces, or where they have a \n. In the fonts of the game are the letters of its languages.

namespace botw {

void StartTalk();                                          // in ModMain()

// The rest on the game's thread, such as in a function of OnFrame.

// Above Link for some seconds, with a voice, while the game goes on: up to 3 lines of 43 letters. It waits until nothing else is said there.
// False: another one is waiting already, or there is no StartTalk().
bool Say(const char* text);

// In the box, while the game stands still for it: up to 3 lines of 40 letters, and 2 to 4 answers of 30 letters, or none. It waits until Link stands there and
// no cutscene is on. answered(which) is called when the box has gone; B takes the last answer. Without answers it gets 0. -1: it could not be asked,
// or another save was loaded meanwhile.
// False: another one isn't over yet, there are 1 or more than 4 answers, no room is left for them behind the text, or there is no StartTalk().
bool Ask(const char* text, const char* const* answers, unsigned count, void (*answered)(int answer));
bool Asking();                                             // one is waiting, or its box is there

}  // namespace botw
