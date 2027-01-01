// The company's money and work, when Economy is installed. Without it a load costs nothing and nobody counts
#pragma once
#include <cstdint>
#include <string>

namespace company {
constexpr const char *CONCRETE = "ready_mix", *ASPHALT = "hot_mix";      // m3 of each, in the price lists
void Join();                                                       // from the first tick
bool WindowOpen();                                                 // its window has the keys
double Affords(const char* what, double most);                     // how many m3 there is money for
void Charge(const char* what, double m3);
void Slabs(double m2);                                             // finished concrete on this map now
void Curbs(double m);
void Asphalt(double m2);                                           // all of it that lies open on this map, whoever laid it
bool Playing();
void Paid(uintptr_t machine);                                      // one we made ourselves costs nothing
void Roads(double m);                                              // metres of road that are built
// What a truck has in it goes along to another map
void Keep(uintptr_t machine, double m3, double age);
bool Kept(uintptr_t machine, double* m3, double* age);
void KeepMix(uintptr_t machine, double m3, double age, bool back);      // hot mix or grindings in the bed of any truck. The load itself travels by itself
bool KeptMix(uintptr_t machine, double* m3, double* age, bool* back);
}
