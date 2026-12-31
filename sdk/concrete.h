// Concrete & Asphalt SDK. This one header is all a code mod needs.
//
// With it your mod can
//   - ask where concrete is wet, how deep it is and how long it still takes
//   - set a pole or a post in concrete, and learn when it holds
//   - see the slabs that were built: how large, how thick, how smooth, how much of it has rebar in it
//   - pour concrete out of a machine of its own
//   - add parts for bridges, such as beams, that a crane sets on our columns and caps, and see what stands
//
// Concrete & Asphalt is optional for your mod. Call ConcreteBind() from your first tick, not from DllMain, so it does not matter which mod
// loads first. It returns null when Concrete & Asphalt is not installed, or is off because it does not know the game's version.
//
// Call everything here from the game's main thread: your tick. Lengths are metres, times are seconds. Hand in the site the game gave
// your tick; for any other all of this answers 0.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CONCRETE_API 2

enum { CONCRETE_ROUGH = 0, CONCRETE_LEVEL = 1, CONCRETE_SMOOTH = 2 };      // as it was poured, level with its boards, smoothed with a float

typedef struct ConcreteWet {
    double deep;         // how thick it lies here
    double top;          // height of its surface
    double age;          // since it was poured
    double left;         // until it is hard. It is ground then, of the game's own material "concrete"
    int finish;
    int form;            // 1: it lies in a form, 0: on open ground
} ConcreteWet;

// How a pole stands.
enum {
    CONCRETE_LOOSE = 0,  // there is not enough concrete round it, or none
    CONCRETE_SETTING = 1,// there is enough, but some of it is wet
    CONCRETE_HOLDS = 2   // hard all round it
};

typedef struct ConcreteSlab {
    uint32_t id;         // it stays the same in this save
    int finished;        // 1: thick enough, and its form was filled up. Only these count as built
    int cells;           // of the ground, a quarter metre each way
    double m2, m3;
    double thick;        // on average
    double top;          // height of its surface
    double smooth;       // share of it that was smoothed with a float, 0 to 1
    double reinforced;   // share of it with rebar in it
    double from[2], to[2];                                        // the rectangle it lies in: x and z
} ConcreteSlab;

typedef struct ConcreteCell { double x, z; int finish; int rebar; } ConcreteCell;      // the middle of one

// A kind of bridge part. It is an item of yours with one body named "thing". A crane brings one near a seat of a type it goes onto, and it is
// set there and stands. All places are in the frame of your model
typedef struct ConcreteSeat { double at[3]; const char* type; } ConcreteSeat;      // something else goes on here
typedef struct ConcreteKind {
    const char* item;    // the id of your item
    const char* name;    // "bridge beam", for the cards
    const char* onto;    // types of seats, with commas between: "column", "beam" or your own. "ground": level ground. "slab": hard concrete of ours
    double foot[3];      // the middle of its underside
    double middle[3];    // the middle of its weight: the "com" of the body
    double eye[3];       // where a hook takes it: its [[recovery]] place
    double half[2];      // of its underside, x and z
    double tall, kg, damping;                                     // kg and damping as in your item
    const ConcreteSeat* seats;
    int seat_count;
} ConcreteKind;
typedef struct ConcretePart {
    char item[48];
    uintptr_t machine;
    double foot[3], yaw;
    double concrete, hard;                                        // in a column form: how full, 0 to 1. hard: 1 when it has set
} ConcretePart;

typedef struct ConcreteApi {
    int version;

    int (*Wet)(uintptr_t site, double x, double z, ConcreteWet* out);      // 1: the concrete here is wet. out may be null

    // A pole of this radius stands here, and concrete closes round it. Say it when you put one up and again after a map was opened: nothing
    // of it is saved. Returns its number, the same one for the same place. 0: refused
    uint32_t (*Stand)(uintptr_t site, double x, double z, double radius);
    // How well it stands: one of the three above. deep: how thick the concrete round it is, wet or hard, may be null. It takes 0.30 m on average
    int (*Holds)(uint32_t pole, double* deep);
    void (*Gone)(uint32_t pole);                                  // you took it away

    int (*Slabs)(uintptr_t site, ConcreteSlab* out, int most);    // returns how many there are
    int (*Cells)(uint32_t slab, ConcreteCell* out, int most);     // of one of them. Returns how many
    unsigned (*Changes)(void);                                    // goes up whenever a slab is another

    // Concrete comes down here: into a wheelbarrow, a form, or on the ground. age: how long ago it was mixed, 0 when it is fresh. Returns
    // how much was taken. In a form it runs level by itself, so pour a little at a time from one place
    double (*Pour)(uintptr_t site, double x, double z, double m3, double age);

    // From version 2 on: check `version` before you use them
    int (*AddPart)(const ConcreteKind* kind);                     // once, in your first tick. 0: refused, or its item is known already. It is copied
    int (*Parts)(uintptr_t site, ConcretePart* out, int most);    // those that stand. Returns how many there are
    unsigned (*PartChanges)(void);                                // goes up whenever one more stands, one comes off, or a form fills
} ConcreteApi;

typedef const ConcreteApi* (*ConcreteGetFn)(int version);
#ifdef __cplusplus
}
#endif
#ifdef _WIN32
#include <windows.h>
static inline const ConcreteApi* ConcreteBind(void) {
    HMODULE h = GetModuleHandleA("concrete.dll");
    ConcreteGetFn get = h ? (ConcreteGetFn)(void*)GetProcAddress(h, "ConcreteGet") : 0;
    return get ? get(CONCRETE_API) : 0;
}
#endif
