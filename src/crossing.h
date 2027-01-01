// A bridge in Planner, when it is installed: from bank to bank, with what it is made of, how deep each footing goes, and where. A footing that is
// set down near its place in the plan goes right there. Without Planner nothing here does anything
#pragma once
#include <string>

namespace crossing {
constexpr const char* SECTION = "concrete";                        // ours in Planner
bool Told();                                                       // Planner knows it
void Open();
void Tick();
bool Footing(double at[3], double* yaw);                           // a planned one is near: that is its place. yaw: turned square to it
std::string Deeper(const double at[3], double ground);             // "" when a footing may stand there, or nothing is planned there
}
