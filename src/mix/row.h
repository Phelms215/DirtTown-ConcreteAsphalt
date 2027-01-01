// Jersey barriers, end to end: where the next one goes, and how many meters stand along a strip. No calls into the game: test/row.cpp tries it
#pragma once
#include "paint.h"

namespace mix::row {
constexpr double LONG = 3, HALF_W = .305, TALL = .81, KG = 1810;   // of one, m
constexpr double BEND = 10 * PI / 180;                             // the most two of them may turn to each other
struct Stood { double x = 0, y = 0, z = 0, yaw = 0; };             // the middle of its foot. One end has a tongue, where its yaw points, the other a groove
struct Goes { bool there = false; Stood at; double off = 0, turn = 0; };      // off: how far it is from there, over the ground; turn: how much it has to turn
double Gap(double bend);                                           // between two of them in the middle, so that their feet just touch on the inside of the bend
Goes Next(const Stood& hung, const std::vector<Stood>& row, double reach);
double Meters(const std::vector<std::pair<Stood, double>>& all, const Strip& s);      // each with its length. Two side by side count once
}
