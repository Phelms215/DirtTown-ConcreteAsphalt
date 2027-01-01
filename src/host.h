// Concrete & Asphalt in the game: which map and save are open, the player and their keys, the ground, and the other mods
#pragma once
#include "../third_party/hand_tools/hand_tools.h"
#include "../third_party/modloader/modloader.h"
#include "../third_party/planner/planner.h"
#include "game/game.h"
#include "game/machine.h"
#include "mix/store.h"
#include <string>
#include <vector>

namespace host {
extern const char* const MOD;
extern const MLApi* ml;
extern const HandToolsApi* hands;                                  // never null once a map is open
extern const PlannerApi* planner;                                  // null when it is not installed
extern std::string folder;                                         // the mod's own, with a slash at its end
extern uintptr_t site;                                             // 0 while no map is open
extern unsigned ticks;                                             // since the map was opened, 60 a second
extern double me[3];                                               // the player, at chest height
extern double ahead[2];                                            // which way they look, along x and z
extern float look;                                                 // and how far down, in radians: below 0 is down
extern bool foot;                                                  // on foot
extern int carried;                                                // the loose piece in their arms, or -1
extern bool work_pressed, work_held, turn_pressed, smooth_held;    // Hand Tools' keys, whatever the player has set them to
extern bool at_barrow;                                             // these keys are the wheelbarrow's just now
extern mix::Land& land;
extern mix::Site ground;                                           // the concrete of the open map
extern mix::Store store;
extern double lasts;                                               // seconds a load stays good in a drum or a hopper
extern double grays;                                               // seconds until new asphalt is gray
extern bool timed;                                                 // the setting that writes into the log how long we take

bool Join();                                                       // finds the other mods. false: Hand Tools is not there
mix::State Open(uintptr_t site, const std::string& map, const std::string& save);
bool Waiting();                                                    // some of this save is not on the map, as its item pack is missing today
void Look();                                                       // the player, each tick
void Settings();
int Model(const char* file);
std::string Says(const char* format, ...);
void Card(const char* title, const std::string& state, const char* work, const char* turn = nullptr, const char* hint = nullptr);
std::string In(double seconds);                                    // "about 4 minutes"
double Aim(double most, double* x, double* z);                     // the spot on the ground the player looks at. How far off it is

mix::Rect RockRect(const Pose& p, const game::Half& h, double* low, double* high);      // what a loose piece covers
bool MachineRect(size_t i, mix::Rect* out, double* low);
Pose Upright(double x, double y, double z, double yaw);
void DrawTri(int model, const mix::Tri& t);                         // a corner of 1 x 1 m: tri_*.mesh
void DrawBar(int model, const double a[3], const double b[3], double wide, double high);      // a box of 1 x 1 x 1, drawn from one point to another
}
