#pragma once
// Link's hearts, his money, and what he is doing. On the game's thread, while Link() is true. His place is in world.hpp, what he carries in items.hpp.
// StartWorld() has to be in ModMain(), or there is no Link: then all are 0 or false, but for Rupees(), which the save has.

namespace botw {

// In quarters of a heart: 12 are three hearts.
int Hearts();                                              // 0: he has none left, or he isn't there
int MostHearts();
bool SetHearts(int quarters);                              // 1 to MostHearts(), else the nearest of the two. HurtLink() in actors.hpp is a blow
bool SetMostHearts(int quarters);                          // whole hearts, 4 to 120. It is kept in the save

int Rupees();
bool AddRupees(int by);                                    // less than 0 takes some. False if he hasn't got that many: then nothing is taken

bool Gliding();                                            // the paraglider is out

}  // namespace botw
