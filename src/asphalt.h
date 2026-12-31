// Hot mix in the game: in the beds of trucks, at the plant, on the ground, under the roller. And how it looks while it is new.
// The paver and the grinder themselves are in trucks.cpp
#pragma once
#include "host.h"

namespace asphalt {
extern mix::Hot hot;
void Open(const mix::State& was);
void Tick();
void Draw();
void Keep(mix::State* s);
unsigned Changes();
bool Any();                                                        // is any of it warm, on the ground or in a bed
double Load(const double at[3], double m3);                        // grindings come down here: into the bed of the truck below. How much it took
bool Under(const double at[3]);                                    // is there a truck with a bed
double Charged(double m3);                                         // m3 of hot mix are made. For how many of them one pays: grindings at the plant make it cheaper
}
