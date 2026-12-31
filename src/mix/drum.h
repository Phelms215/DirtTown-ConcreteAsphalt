// What a truck, a paver or the towed mixer has in it, and how long it stays good there.
#pragma once
#include "ground.h"

namespace mix {
constexpr double TRUCK = 7, HOPPER = 12, TOWED = .35;              // m3 each of them holds
constexpr double BAG = TOWED / 4;                                  // m3 of concrete one bag of cement makes
constexpr double TURNS = 40;                                       // s in the drum until gravel and cement are concrete
constexpr double STIFFENS = .75;                                   // of its time in the drum: from then on it pours half as fast

struct Drum {
    double m3 = 0, age = 0;
    double gravel = 0, cement = 0, mixing = 0;                     // the towed mixer: not mixed yet. cement: the m3 it is enough for
};
double Fill(Drum& d, double m3, double holds);                     // how much went in
double Out(Drum& d, double m3);                                    // how much came
enum class Turn { none, stiff, off };                              // what has just happened to it
Turn Age(Drum& d, double seconds, double lasts);
inline bool Off(const Drum& d, double lasts) { return d.m3 > 0 && d.age >= lasts; }
double Poured(const Drum& d, double lasts, double sets);           // how old it is once it lies still: at the end of its time in the drum half set
double Heat(const Drum& d, double lasts);                          // of asphalt: 160 degrees when it is fresh, 110 at the end

double Gravel(Drum& d, double m3);                                 // how much went in
bool Cement(Drum& d);                                              // a bag. false: there is enough in for all the drum holds
bool Mix(Drum& d, double seconds);                                 // true when a batch has just come ready
double Runs(const Drum& d, double tipped);                         // m3 that no longer stays in when it is tipped so far, 0 to 1

}
