// The cheats, all on the game's own thread. How each one works is from Tomb Raider Remastered Remastered (src/god.cpp,
// air.cpp, fireproof.cpp, fly.cpp, featherfall.cpp, noslide.cpp, jump.cpp, giveall.cpp; linerec, MIT).
#pragma once
#include <cstdint>

#include "games.h"
#include "../sdk/trml.hpp"

namespace cheats {

enum Cheat { GOD, AIR, FIREPROOF, FLY, FEATHER, FOOTING, DOUBLE_JUMP, INFINITE_JUMP, SPRINT, ONE_HIT, AMMO, SUPPLIES, FLARE, CHEATS };
extern bool on[CHEATS];              // as the menu had them when this tick began

extern uint8_t* base;                // the game's DLL
template <class T> T& at(uint8_t* p, uint32_t offset) { return *reinterpret_cast<T*>(p + offset); }
template <class T> T& global(uint32_t rva) { return at<T>(base, rva); }
inline uint8_t* lara() { return global<uint8_t*>(tomb::now->lara_item); }   // null between levels
inline uint8_t* info() { return base + tomb::now->lara_info; }
// On her own feet, or in the air: not swimming, not on a vehicle.
inline bool riding() { return tomb::now->info_vehicle && at<int16_t>(info(), tomb::now->info_vehicle) != -1; }
inline bool on_foot() {
    const int16_t water = at<int16_t>(info(), tomb::INFO_WATER_STATUS);
    return (water == 0 || water == 4) && !riding();
}
void pose(uint8_t* item, int16_t anim, int16_t state);   // an animation from its first frame
bool low(int16_t state);              // crouching or on all fours (TR3)
bool in_flight();                    // Fly Mode has her in the air
extern void (*sound)(bool high);     // heard when a key was used: there is nothing else to see (the tests listen here)

// Before and after the game moves her. She is there; she may be dead.
void protect_pre(uint8_t* item);
void protect_post(uint8_t* item);
void move_pre(uint8_t* item);
void move_post(uint8_t* item);
void flare_pre();
void ammo_pre();
void ammo_post();                    // also when she is gone by then: it takes back what ammo_pre lent
bool hook_harm(trml::Mod&);          // false = God Mode works only before and after she moves
bool hook_fire(trml::Mod&);          // false = that cheat cannot work
bool hook_flight(trml::Mod&);
bool hook_slopes(trml::Mod&);
bool hook_weapons(trml::Mod&);
bool hook_supplies(trml::Mod&);
bool hook_flares(trml::Mod&);

int give_weapons();                  // the guns that are new
struct Given { int medipacks, found; };
Given give_items();                  // medipacks, and whatever still lies in the level

}  // namespace cheats
