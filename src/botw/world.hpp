#pragma once
// The running game: a call for every frame, Link, and which map this is.
//
// Everything in botw/ belongs on the game's own thread: call it from an OnFrame function, not from a thread of base::StartThread.
#include <cstdint>

namespace botw {

struct Matrix {                                            // turns and moves, as the game keeps it
    float m[3][4];
    float X() const { return m[0][3]; }
    float Y() const { return m[1][3]; }                    // up
    float Z() const { return m[2][3]; }
};
Matrix Standing(float x, float y, float z, float turn);    // upright, looking to `turn` (radians, 0 is +z)
bool Sane(float x, float y, float z);                      // numbers, and not far outside of the map

void StartWorld();                                         // in ModMain(), any number of times
void OnFrame(void (*f)());                                 // once per frame of the game, before its actors move. Up to 32

// Holds the game while it starts, before it looks for save files and shows the title: for as long as `wait` returns true.
// It is asked once per frame, and pictures are drawn meanwhile, so a mod can show a screen of its own.
void HoldStart(bool (*wait)());                            // in ModMain(). Of several mods all have to be done

// Link's place and turn. False while there is no Link: at the title, while loading. He stands still while the game is paused.
bool Link(Matrix& out);
uintptr_t LinkActor();                                     // the game's own object, 0 when Link() is false
bool MoveLink(const Matrix& to);                           // at once, without loading. For short ways and for tests

float TurnOf(const Matrix& m);                             // where it looks to, as for Standing()

const char* MapType();                                     // "MainField", "CDungeon", "MainFieldDungeon", ...
const char* MapName();                                     // in the main field the area, such as "E-6"; else "Dungeon012", ...

// Where a place is in the picture: -1 to 1 like base::screen::Vertex, and how far away. False if it is behind the camera.
// This one is for the drawing thread, too.
bool InPicture(float x, float y, float z, float& across, float& up, float& metres);

}  // namespace botw
