// What the player does by hand: the float, the screed, laying bars, the bags of cement, and what empty hands can do
#pragma once
#include "host.h"

namespace work {
HandGrip Grip(int kind);                                           // how each loose thing is held
void Held(int kind, HandHeld* h);
void LetGo();
void Shift(int kind, Pose* p);                                     // where the thing in the arms is drawn: the float and the screed lie on the concrete
bool Ready();                                                      // the hands have been as they are for a moment. The press that filled or emptied them does nothing more
void Changed();                                                    // they are otherwise now
void Open();
void Tick();
void Draw();
}
