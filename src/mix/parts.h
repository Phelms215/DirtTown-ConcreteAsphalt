// The big parts of a bridge: footings, columns, caps, and the form a column is cast in. Each kind says what it goes onto, and where the next one
// goes on it. So a new kind is a few lines of data (parts.toml, or AddPart in the SDK), and nothing here has to change for it.
// No calls into the game: test/parts.cpp tries it.
#pragma once
#include "data.h"
#include <string>
#include <vector>

namespace mix {
struct SeatSpot { double at[3] = {}, yaw = 0; };                       // a place in the world. yaw: which way its z points
struct Seat { double at[3] = {}; std::string type; };              // of a part, in its own frame: something goes on here
struct Kind {
    std::string item, name;                                        // "conc_column", "column"
    std::vector<std::string> onto;                                 // types of seats it goes onto. "ground": anywhere on the ground. "slab": on hard concrete of ours
    double foot[3] = {}, middle[3] = {}, eye[3] = {};              // the middle of its underside, that of its weight, and where a hook takes it
    double half[2] = {};                                           // of its underside
    double tall = 0, kg = 0, damp = 0;
    std::vector<Seat> seats;
    double holds = 0, inside = 0, floor = 0;                       // a form: m3 it takes, half its width inside, and how high its inside begins
    std::string makes;                                             // and what stands there once that is hard
    bool On(const char* type) const;
};
bool Read(const Data& d, std::vector<Kind>* out, std::string* why);      // [[part]] and [[part_seat]]

struct Part {                                                      // one that is up, as it is saved
    std::string item;
    double foot[3] = {}, yaw = 0;
    bool based = false;                                            // on the ground or on a slab, not on another part
    double m3 = 0, age = 0;                                        // concrete in a form
};
SeatSpot SeatAt(const Kind& k, const Part& p, size_t seat);
bool SitsOn(const Kind& k, const Part& p, const double foot[3]);    // is that where one of its seats is
double Square(double yaw, double to);                              // the nearest to yaw of the four ways that are square to `to`

// One that hangs on a hook, over a place it may go to. off: from there to its foot, m. up: the cosine of its lean
enum class Fit { AWAY, NEARBY, TILTED, ONTO };
Fit Fits(const double off[3], double up);
}
