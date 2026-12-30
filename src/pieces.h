// The loose things: flat boards, bars, bags of cement, the float and the screed. Each is a tool of Hand Tools, so it is lifted, carried and
// put down like any other. Boards that stand are loose pieces too, but ours alone
#pragma once
#include "host.h"

namespace pieces {
enum { REBAR_200 = mix::SIZE_COUNT, REBAR_100, BAG, FLOAT, SCREED, KINDS };      // before them: the boards, by their size
struct Figures {                                                   // where things are on the models, from tools/models.py
    double truck_lip[3], truck_post[3], screed, trailer_lip[3], trailer_mouth[3], trailer_empty = 70, blade[3], pitch = 35, sole = -.045, grip[3];
};
extern Figures figures;

void Join();                                                       // once
void Open();                                                       // the models of a map that was opened
void Tick();                                                       // unpacks what was delivered, and puts what had no room yet
std::string Title(int kind);
int KindOf(size_t rock);                                           // -1: not one of ours
bool TakeUp(int kind);                                             // a new one into the player's empty arms
void UseUp();                                                      // the one in their arms is gone
void Put(int kind, const double at[3], double yaw);                // lays one down. at: the middle of its lower side

game::Half HalfOf(int size, int cuts);                             // of a board that stands
bool PutBoard(const mix::Board& b, double high);                   // on ground so high. false: the game has no room for it there
bool Variant(size_t rock, int* size, int* cuts);                   // a board that stands, or stood
void DrawForm(int size, const Pose& p);                            // foot of its inner face
}
