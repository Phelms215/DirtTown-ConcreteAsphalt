// Lines on the road: the striper one pushes, its paint, what is drawn, and the lines of a plan. The math is in mix/paint.h
#pragma once
#include "host.h"
#include "mix/paint.h"

namespace lines {
void Open(const mix::State& was);
void Keep(mix::State* s);
void Fresh();                                                      // looks at every line, before the game's own save: what was milled a moment ago is not in it
unsigned Changes();
void Tick();
void Draw();
void Push(HandHeld* h);                                            // the striper in the hands: it stands on the road and is pushed
void LetGo();
void Pail(int kind, HandHeld* h);                                  // a pail of paint in the arms
void DrawStriper(const Pose& p, double below, bool held);          // below: how far below the middle of its piece the ground is
double Share(const mix::Strip& s);                                 // percent of the strip's lines that are painted. Below 0: not known yet
}
