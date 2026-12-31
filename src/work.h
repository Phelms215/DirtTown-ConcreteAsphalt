// What the player does by hand: the float, the screed, laying bars, the bags of cement, and what empty hands can do
#pragma once
#include "host.h"

namespace work {
HandGrip Grip(int kind);                                           // how each loose thing is held
void Held(int kind, HandHeld* h);
void LetGo();
void Shift(int kind, Pose* p);                                     // where the thing in the arms is drawn: the float and the screed lie on the concrete
// Which way a board or a bar in the arms goes: square to the form there, and of the four ways that leaves, the one that suits where the
// player looks. A tap of the key turns it by a quarter, holding it turns it slowly. Then it stays that way until it is out of the arms, and
// what is taken up next within a minute lies square to it
struct Turner {
    bool set = false;                                              // the player has turned this one
    double yaw = 0;
    double Square(double form);                                    // to what it is square now. Asked first, each tick. form: the way of the boards there
    void Step(bool key, double comes);                             // comes: how it goes by itself
private:
    double kept = 0;
    bool keeps = false, was = false, spun = false;
    unsigned since = 0, last = 0;
};
double Lies(double x, double z, double* bx, double* bz);            // the way the boards there stand, 0: square to the map. bx, bz: a place on the nearest that is not
bool Ready();                                                      // the hands have been as they are for a moment. The press that filled or emptied them does nothing more
void Changed();                                                    // they are otherwise now
void Open();
void Tick();
void Draw();
}
