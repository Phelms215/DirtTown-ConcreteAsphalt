// What sdk/concrete.h gives to other mods
#pragma once
namespace api {
extern bool on;
void Join();                                                       // in the first tick: tells Scenarios what we count
void Open();                                                       // a map was opened: the poles of the last one are gone
}
