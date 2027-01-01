// Jersey barriers. One that stands is a loose piece, so a row of hundreds costs the game little and stays there. For a hook it becomes a machine of
// one body with lifting eyes, and once it stands again it is a loose piece. With them the clamp that lifts one, and the bundle from the shop
#pragma once
#include "host.h"
#include "mix/row.h"
#include <utility>

namespace jersey {
void Know(const mix::Data& figures);                               // where chains hold, from figures.toml
void Open();
void Tick();
void Draw();
bool Empty(bool can_press);                                        // empty hands before a barrier, a bundle or the clamp. True: it has shown its card
std::vector<std::pair<mix::row::Stood, double>> Standing();        // each with its length, those on bridges too
}
