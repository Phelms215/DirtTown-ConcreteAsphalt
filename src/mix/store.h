// What a map has of ours, kept beside the player's saves: one file for each save of the game. The file knows two states, the latest
// one and the one at the time of the game's own save. So a player who quits without saving finds things as that save has them.
// What went with older saves is kept as well: who goes back to one finds things as they were in it.
#pragma once
#include "paint.h"
#include "parts.h"
#include "paving.h"
#include "rest.h"
#include "site.h"
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace mix {
struct Rig { std::string item; double at[3] = {}; Drum load; double wide = 0, deep = 0; };      // a truck, a paver, a towed mixer, a grinder. wide, deep: as it is set, 0: as it comes
struct Haul { std::string item; double at[3] = {}; double m3 = 0, age = 0; bool back = false; double held = 0; };      // hot mix in the bed of any truck. held: so much of it is on its way into a hopper, and not in the game's bed. back: grindings, or mix that went cold, for the plant
struct Pallet { double at[3] = {}; int left = 0; };                 // of cement, with some of its bags gone
struct Striper { double at[3] = {}; double liters[2] = {}; };      // the thing one paints lines with: white, yellow
struct State { std::vector<Board> boards; Site::Kept site; std::vector<Rig> rigs; Hot::Kept asphalt; std::vector<Haul> hauls; double grindings = 0; std::vector<Part> parts; std::vector<Pallet> pallets; paint::Kept paint; std::vector<Striper> stripers; Rest rest; };      // grindings: m3 at the plant. others: what a newer version wrote. It stays in the file
struct Book { std::string stamp; State now, saved; double format = 1; Table top; };      // stamp: which writing of the game's save `saved` goes with. format, top: as a newer version of ours wrote them, which stays so
using Gone = std::function<bool(const std::string& item)>;         // the game does not know it today: its item pack is missing. What we have of such a thing waits in State::rest
std::string Print(const Book& b);
bool Read(const std::string& text, Book* out, std::string* why, const Gone& gone = nullptr);

class Store {
public:
    using Job = std::function<void()>;
    std::function<void(Job)> later = [](Job job) { job(); };       // the game gives these to another thread, one after the other
    std::function<void()> wait = [] {};                            // until all of them are done
    Gone gone;
    int quiet = 2;                                                 // seconds the game's save has to lie still before we read it
    // A map was opened. home: where our files are. save: the game's save it came from, "" for a new game. What was there then
    State Open(const std::string& home, const std::string& map, const std::string& save);
    void Put(State now);                                           // the latest. Written every time
    bool Saved(const std::string& save) const;                     // has the game saved since, or into another slot? Then Mark it
    void Mark(const std::string& save, State now);
    void Again();                                                  // every few seconds: what could not be written is tried once more
    void Close();
    std::string Trouble();                                         // what went wrong since it was last asked, for the log. "": nothing
    std::string Note();                                            // what else the log should say: it may be from another thread, and is no trouble
private:
    std::string NewFile() const, File() const;
    void Write();
    void Older();                                                  // what goes with the game's save is put beside the others that are kept, see kept.h
    void Now(bool fresh);
    struct Due { std::string save, stamp; std::shared_ptr<const Book> book; bool fresh = false; } due;
    std::string home, map, save, stamp, left;                      // left: the new game's file, until the save has its own
    std::shared_ptr<std::atomic<bool>> failed = std::make_shared<std::atomic<bool>>(false);      // the last writing. Set where it is written
    Book book;
    bool open = false;
};
}
