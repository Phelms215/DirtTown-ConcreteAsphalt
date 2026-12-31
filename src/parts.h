// The big parts of a bridge in the game. A crane brings one over its place, and there it goes on by itself and stands. A column form that stands is
// filled from the pump's hose, and once that is hard the form comes off and a column stands there. What goes onto what is data: see mix/parts.h
#pragma once
#include "host.h"
#include "mix/parts.h"

namespace parts {
void Know(const mix::Data& figures);                               // the kinds there are, from figures.toml
bool Add(const mix::Kind& k);                                      // one more, from another mod. false: it is not complete, or its item is known
const std::vector<mix::Kind>& Kinds();
void Open(const std::vector<mix::Part>& was);
void Close();
std::vector<mix::Part> Keep();
unsigned Changes();
int Standing(int i, mix::Part* out, uintptr_t* m);                 // how many stand, and one of them
bool Any();                                                        // is concrete in a form
void Early();                                                      // each tick from the first: what stands is held before it can fall
void Tick();
void Draw();
bool Empty(bool can_press);                                        // empty hands beside one. true: the card is ours
struct Mouth { double middle[3]; double level; };                  // of a form: the middle of its upper edge, and how high the concrete stands in it
bool MouthAt(const double hose[3], Mouth* out);                    // the hose's end is over one, or in it
double Pour(const double hose[3], double m3, double age, const char** full);      // how much it took
std::string InForm(const double hose[3]);                          // "0.80 of 1.60 m3 are in the form"
}
