// The mixer trucks, the towed mixers, the pavers and the batch plant. What is in one belongs to that one: any number of them can work at
// the same time, at one form too
#pragma once
#include "host.h"

namespace trucks {
void Open(const std::vector<mix::Rig>& saved);
void Tick();
void Draw();                                                       // what runs out of them
std::vector<mix::Rig> Keep();
unsigned Changes();                                                // goes up when something in one of them is another
bool Any();                                                        // is anything in any of them
bool Under(double x, double z);                                    // below a chute or a drum's lip: a wheelbarrow may go there
double Gravel(double x, double z, double m3);                      // thrown at the mouth of a towed mixer. How much went in
void Bag(HandHeld* h);                                             // a bag of cement in the arms
bool Empty(bool can_press);                                        // empty hands at a towed mixer. true: the card is ours
}
