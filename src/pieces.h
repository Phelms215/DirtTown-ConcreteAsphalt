// The loose things: flat boards, bars, bags of cement, the float and the screed. Each is a tool of Hand Tools, so it is lifted, carried and
// put down like any other. Boards that stand are loose pieces too, but ours alone
#pragma once
#include "host.h"
#include "mix/pump.h"

namespace pieces {
enum { REBAR_200 = mix::SIZE_COUNT, REBAR_100, BAG, FLOAT, SCREED, REMOTE, STRIPER, WHITE_PAINT, YELLOW_PAINT, KINDS };      // before them: the boards, by their size
struct Figures {                                                   // where things are on the models, from tools/models.py
    double truck_lip[3], truck_post[3], screed, trailer_lip[3], trailer_mouth[3], trailer_empty = 70, blade[3], pitch = 35, sole = -.045, grip[3];
    double hopper[3] = { 0, 1.2, 3 }, heap[3] = { 1.4, .9, 1.1 }, drum = 0, belt[3] = { 0, 3, 8 }, belt_post[3] = { 0, 2, 3 };      // of the paver: the middle of its hopper's floor, and half of what lies in it when it is full. Of the grinder: the drum, the end of the belt and its foot
    mix::BoomShape boom;                                           // of the pump truck: its arms, where the hose hangs, the mouth of its hopper, the remote control, and the feet of its legs
    double pump_tip[3] = {}, pump_hopper[3] = {}, pump_remote[3] = {}, pump_foot[2] = { 1.28, .47 }, pump_foot_z[2] = { .7, -4.98 }, pump_lean[2] = { .35, .937 };
};
extern Figures figures;

void Join();                                                       // once
void Open(const std::vector<mix::Pallet>& pallets);                 // the models of a map that was opened, and the cement that was left on its pallets
void Tick();                                                       // unpacks what was delivered, and puts what had no room yet
std::vector<mix::Pallet> Keep();
unsigned Changes();                                                // goes up when a bag was taken off a pallet or put back
bool Empty(bool can_press);                                        // with empty hands before a pallet of cement: takes a bag. True: there is one, and it has shown its card
bool PutBack(bool pressed);                                        // the bag in their arms, before a pallet with room for it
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
