// Boards that stand: how one is stood up and taken down again, and how the forms are told of them
#pragma once
#include "host.h"

namespace forms {
void Open(const std::vector<mix::Board>& saved);
void Tick();                                                       // looks which boards stand
void Held(int size, HandHeld* h);                                  // a flat one in the arms
bool Empty(bool can_press);                                        // empty hands near a board that stands. true: the card is ours
void Draw(int carried);
const std::vector<mix::Board>& All();
}
