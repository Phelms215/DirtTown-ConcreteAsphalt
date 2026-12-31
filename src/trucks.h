// The mixer trucks, the towed mixers, the pavers, the grinders and the batch plant. What is in one belongs to that one: any number of them can work at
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
bool PlantAt(const double at[3]);                                  // is a batch plant near enough to load here
// The hoppers of the pavers, for the trucks that feed them
int HopperNear(const mix::Rect& r, double reach);                  // the one nearest to this truck. -1: none
double HopperRoom(int paver);                                      // m3. None while what is in it is cold
double HopperHas(int paver);
void Feed(int paver, double m3, double age);
bool Empty(bool can_press);                                        // empty hands at a towed mixer. true: the card is ours
bool TakeRemote(bool can_press);                                   // empty hands beside a pump truck
void Remote(HandHeld* h);                                          // the pump's remote control in the hands
}
