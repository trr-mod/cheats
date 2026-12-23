// One-Hit Kills, Infinite Ammo.
#include "cheats.h"

#include <iterator>

namespace cheats {

namespace {

// Whatever weapon of hers hits an enemy, a bullet, a harpoon, a grenade or a rocket, the game first calls this function with
// what is hit, and then takes the damage from the hit points as they are now. With one left any hit is the last one, and all
// that belongs to a kill happens as always. (A huge damage would not do: six pellets of it, and the 16 bits go round.)

void (*g_weapon_hit)(uint8_t*, int16_t, int) = nullptr;

// Not to be killed like this: who does not lose hit points for good, or not yet.
bool spared(uint8_t* item) {
    const int16_t object = at<int16_t>(item, tomb::ITEM_OBJECT);
    switch (tomb::now->bit) {
        case TRML_GAME_TR1: return object == tomb::TR1_DOUBLE;      // what it loses, she loses ten times
        case TRML_GAME_TR3:                                         // these two are filled up again in every tick
            return object == tomb::TR3_SOPHIA || (object == tomb::TR3_TONY && at<int16_t>(item, tomb::ITEM_TONY_PHASE) != 2);
    }
    return false;
}

void weapon_hit(uint8_t* item, int16_t gun, int damage) {
    g_weapon_hit(item, gun, damage);                 // (it counts for the achievements: with the real numbers)
    if (!on[ONE_HIT] || !item || item == lara() || spared(item)) return;
    int16_t& hp = at<int16_t>(item, tomb::ITEM_HITPOINTS);
    if (hp > 1) hp = 1;
}

// ---- Infinite Ammo ----
// All her shots are fired while she moves, a harpoon from the submarine of TR3 too. For that time every gun that is not empty
// has some rounds more, and then again what it had: with the last round she neither runs dry between two hands or six pellets,
// nor changes to the pistols. The harpoon gun is given as many as make her reload after every fourth shot, as always.

constexpr int32_t LENT = 12;                         // more than she fires in one tick, and a multiple of 4
int32_t g_had[std::size(tomb::TR1.rounds)] = {}, g_lent[std::size(tomb::TR1.rounds)] = {};
int32_t g_harpoons = 0;                              // fired with the cheat on

}  // namespace

void ammo_pre() {
    for (size_t i = 0; i < std::size(g_had); ++i) {
        const uint32_t field = tomb::now->rounds[i];
        g_lent[i] = 0;
        if (!on[AMMO] || !field) continue;
        int32_t& left = at<int32_t>(info(), field);
        if (left < 1) continue;
        g_had[i] = left;
        g_lent[i] = LENT;
        if (field == tomb::now->harpoons) g_lent[i] += -(left + g_harpoons) & 3;
        left += g_lent[i];
    }
}

void ammo_post() {
    for (size_t i = 0; i < std::size(g_had); ++i) {
        if (!g_lent[i]) continue;
        int32_t& left = at<int32_t>(info(), tomb::now->rounds[i]);
        const int32_t rest = left - g_lent[i];
        if (rest < g_had[i] && tomb::now->rounds[i] == tomb::now->harpoons) g_harpoons += g_had[i] - rest;
        left = rest > g_had[i] ? rest : g_had[i];    // (more: she picked some up)
        g_lent[i] = 0;
    }
}

bool hook_weapons(trml::Mod& mod) {
    const uint32_t rva = tomb::now->weapon_hit;
    switch (tomb::now->bit) {
        case TRML_GAME_TR1: return mod.hook(rva, {0x48, 0x89, 0x5C, 0x24, 0x08}, &weapon_hit, &g_weapon_hit);
        case TRML_GAME_TR2: return mod.hook(rva, {0x48, 0x89, 0x5C, 0x24, 0x10}, &weapon_hit, &g_weapon_hit);
        case TRML_GAME_TR3: return mod.hook(rva, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20}, &weapon_hit, &g_weapon_hit);
    }
    return false;
}

}  // namespace cheats
