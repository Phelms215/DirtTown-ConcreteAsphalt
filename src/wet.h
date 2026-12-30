// Wet concrete in the game: where it lands, what steps in it, and what one sees of it
#pragma once
#include "host.h"

namespace wet {
void Join();
void Open();
void Tick();
void Draw();
struct Poured { double took = 0; const char* full = nullptr; };    // full: what is full now, for the player
// Comes down here: into a wheelbarrow, a form, or on the ground
Poured Pour(double x, double z, double m3, double age);
bool BarrowAt(double x, double z, bool* full);                     // a wheelbarrow has its tray there
bool Over(double* x, double* z, double reach);                     // to the nearest form within reach, when it would land beside it: from a wheelbarrow it goes over the board
}
