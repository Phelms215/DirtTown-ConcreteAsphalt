// What a map has of ours, kept beside the player's saves: one file for each save of the game. The file knows two states, the latest
// one and the one at the time of the game's own save. So a player who quits without saving finds things as that save has them.
#pragma once
#include "parts.h"
#include "paving.h"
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
struct State { std::vector<Board> boards; Site::Kept site; std::vector<Rig> rigs; Hot::Kept asphalt; std::vector<Haul> hauls; double grindings = 0; std::vector<Part> parts; std::vector<Pallet> pallets; };      // grindings: m3 at the plant
struct Book { std::string stamp; State now, saved; };              // stamp: which writing of the game's save `saved` goes with
std::string Print(const Book& b);
bool Read(const std::string& text, Book* out, std::string* why);

class Store {
public:
    using Job = std::function<void()>;
    std::function<void(Job)> later = [](Job job) { job(); };       // the game gives these to another thread, one after the other
    std::function<void()> wait = [] {};                            // until all of them are done
    // A map was opened. home: where our files are. save: the game's save it came from, "" for a new game. What was there then
    State Open(const std::string& home, const std::string& map, const std::string& save);
    void Put(State now);                                           // the latest. Written every time
    bool Saved(const std::string& save) const;                     // has the game saved since, or into another slot? Then Mark it
    void Mark(const std::string& save, State now);
    void Again();                                                  // every few seconds: what could not be written is tried once more
    void Close();
    std::string Trouble();                                         // what went wrong since it was last asked, for the log. "": nothing
private:
    std::string NewFile() const, File() const;
    void Write();
    std::string home, map, save, stamp, left;                      // left: the new game's file, until the save has its own
    std::shared_ptr<std::atomic<bool>> failed = std::make_shared<std::atomic<bool>>(false);      // the last writing. Set where it is written
    Book book;
    bool open = false;
};
}
