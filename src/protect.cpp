// God Mode, Infinite Oxygen, Fireproof.
#include "cheats.h"

namespace cheats {

bool low(int16_t state) {
    return tomb::now->bit == TRML_GAME_TR3 && (state == tomb::ST_CROUCH || state == tomb::ST_CROUCH_ROLL || state == tomb::ST_CRAWL_STOP ||
           state == tomb::ST_CRAWL || (state >= tomb::ST_CRAWL_LEFT && state <= tomb::ST_CRAWL_BACK));
}

namespace {

// ---- God Mode ----
// What enemies and most traps take goes through one function of the game, and is given back there: some of it comes between
// her moves (in TR3 flames burn her as they are drawn), when it would be seen, and with few hit points left be her death,
// over and over. For the rest, before and after she moves she gets back the hit points she had; more of them (a medipack) are
// hers to keep. What kills at once (boulders, spikes, a fall) starts a death animation: she is put back on her feet. A trap
// that goes on "killing" her does so every tick, and she can walk out of it. If she was dead before, she stays so. After a
// jump of the level's clock (another level, a save) what she has then counts, not what she had.

constexpr int32_t CLOCK_JUMP = 30;         // ticks. A save closer than that has much the same hit points
bool g_alive = false, g_low = false;       // and crouching or on all fours: there may be no room to stand
int16_t g_kept = 0, g_air = 0, g_anim = 0; // what she had; 0 hit points = nothing to give back
int32_t g_clock = 0;

// Has she begun to die, or did she only run out of hit points?
bool dying(uint8_t* item) {
    return at<int16_t>(item, tomb::ITEM_ANIM) != g_anim || at<int16_t>(item, tomb::ITEM_STATE) == tomb::ST_DEATH ||
           at<int16_t>(item, tomb::ITEM_STATE + 2) == tomb::ST_DEATH;
}

void revive(uint8_t* item) {
    at<int16_t>(item, tomb::ITEM_HITPOINTS) = g_kept;
    if (tomb::now->info_electric) at<int16_t>(info(), tomb::now->info_electric) = 0;
    bool seized = false;                                      // (TR2, 3: a shark or a yeti has her, in an animation of its own)
    if (tomb::now->info_flags) {
        uint16_t& flags = at<uint16_t>(info(), tomb::now->info_flags);
        seized = (flags & tomb::INFO_EXTRA_ANIM) != 0;
        flags &= static_cast<uint16_t>(~tomb::INFO_EXTRA_ANIM);
        if (seized) at<int16_t>(info(), tomb::INFO_AIR) = g_air;     // (that took all of it)
    }
    if (!seized && !dying(item)) return;
    if (on_foot()) {                                          // (in water the swimming goes on by itself)
        if (at<uint16_t>(item, tomb::ITEM_FLAGS) & tomb::ITEM_AIRBORNE) {
            pose(item, tomb::ANIM_FALL_FORWARD, tomb::ST_FORWARD_JUMP);
        } else {
            if (g_low) pose(item, tomb::ANIM_CROUCH, tomb::ST_CROUCH);   // (the game lets her up where there is room)
            else pose(item, tomb::ANIM_STOP, tomb::ST_STOP);
            at<int16_t>(item, tomb::ITEM_SPEED) = 0;
            at<int16_t>(item, tomb::ITEM_FALL_SPEED) = 0;
        }
    } else if (seized && !riding()) {
        pose(item, tomb::ANIM_TREAD, tomb::ST_TREAD);
    }
    int16_t& hands = at<int16_t>(info(), tomb::INFO_GUN_STATUS);
    if (hands == 1) hands = 0;                                // (dying keeps them busy)
}

void god(uint8_t* item) {
    int16_t& hp = at<int16_t>(item, tomb::ITEM_HITPOINTS);
    const int32_t clock = global<int32_t>(tomb::now->level_timer);
    if (hp > 0 && (clock < g_clock || clock > g_clock + CLOCK_JUMP)) g_kept = 0;
    g_clock = clock;
    if (on[GOD]) {
        if (tomb::now->info_poison) at<int16_t>(info(), tomb::now->info_poison) = 0;
        if (hp > 0) hp = hp < g_kept ? g_kept : hp;
        else if (g_alive) revive(item);
    }
    g_alive = hp > 0;
    g_kept = g_alive ? hp : 0;
    g_air = at<int16_t>(info(), tomb::INFO_AIR);
    g_anim = at<int16_t>(item, tomb::ITEM_ANIM);
    if (g_alive) g_low = low(at<int16_t>(item, tomb::ITEM_STATE));
}

int (*g_hurt)(int, int, uint32_t, int, void*) = nullptr;

int hurt(int damage, int other, uint32_t time, int always, void* by) {
    uint8_t* item = lara();
    if (!on[GOD] || !item) return g_hurt(damage, other, time, always, by);
    int16_t& hp = at<int16_t>(item, tomb::ITEM_HITPOINTS);
    uint16_t& flags = at<uint16_t>(item, tomb::ITEM_FLAGS);
    const int16_t had = hp;
    const uint16_t hit = flags & tomb::ITEM_HIT;
    const int took = g_hurt(damage, other, time, always, by);
    // Meant to kill whatever she had left: a death animation follows, which revive() has to undo.
    if (had < 1 || took < 0 || took >= tomb::LARA_MAX_HITPOINTS) return took;
    hp = had;
    flags = static_cast<uint16_t>((flags & ~tomb::ITEM_HIT) | hit);
    return 0;
}

// ---- Infinite Oxygen ----
// A full supply is 0x708 or 0xA8C, as the game is set: the highest value seen. In TR3 there is her warmth, too.

void air() {
    static int16_t full = 0x708;
    int16_t& left = at<int16_t>(info(), tomb::INFO_AIR);
    if (left > full) full = left;
    if (!on[AIR]) return;
    left = full;
    if (tomb::now->info_warmth) at<int16_t>(info(), tomb::now->info_warmth) = tomb::MAX_WARMTH;
}

// ---- Fireproof ----
// Lava floors do nothing. Flames run with the water status of the old fly cheat, for which the game itself puts out what
// burns on her and sets nothing alight; what they, and drops of lava, still take from her is given back. In TR2 and 3 a lava floor
// is one of the things TestTriggers looks for in the floor data, always as the first: it is given what comes after it.
// So it is when she flies: there the game takes a swimmer for somebody who touches the floor, however high above it she is.

void (*g_lava_burn)(uintptr_t) = nullptr;
void (*g_flame)(int16_t) = nullptr;
void (*g_lava_drop)(int16_t) = nullptr;
void (*g_triggers)(const uint16_t*, int) = nullptr;
void (*g_fire)(int16_t) = nullptr;

void unhurt(void (*control)(int16_t), int16_t fx) {
    uint8_t* item = lara();
    if (!item) return control(fx);
    int16_t& hp = at<int16_t>(item, tomb::ITEM_HITPOINTS);
    uint16_t& flags = at<uint16_t>(item, tomb::ITEM_FLAGS);
    const int16_t had = hp;
    const uint16_t hit = flags & tomb::ITEM_HIT;
    control(fx);
    if (had < 1 || hp >= had) return;
    hp = had;
    flags = static_cast<uint16_t>((flags & ~tomb::ITEM_HIT) | hit);   // (or she would flinch)
}

void lava_burn(uintptr_t item) {
    if (!on[FIREPROOF]) g_lava_burn(item);
}
void triggers(const uint16_t* data, int heavy) {
    if ((on[FIREPROOF] || in_flight()) && data && !heavy && (*data & tomb::FD_KIND) == tomb::FD_LAVA) data = *data & tomb::FD_LAST ? nullptr : data + 1;
    g_triggers(data, heavy);
}
void as_cheat(void (*control)(int16_t), int16_t fx) {
    if (!on[FIREPROOF]) return control(fx);
    int16_t& water = at<int16_t>(info(), tomb::INFO_WATER_STATUS);
    const int16_t was = water;
    water = 3;
    unhurt(control, fx);
    if (water == 3) water = was;
}
void flame(int16_t fx) { as_cheat(g_flame, fx); }
void fire(int16_t fx) { as_cheat(g_fire, fx); }
void lava_drop(int16_t fx) {
    if (!on[FIREPROOF]) return g_lava_drop(fx);
    unhurt(g_lava_drop, fx);
}

}  // namespace

void protect_pre(uint8_t* item) {
    god(item);
    air();
}
void protect_post(uint8_t* item) { god(item); }

bool hook_harm(trml::Mod& mod) {
    // (GOG's game keeps other registers here: it begins with other instructions. So do the Gold Edition's TR2 and TR3)
    const bool older = tomb::now->build == TRML_BUILD_GOLD && tomb::now->bit != TRML_GAME_TR1;
    if (tomb::now->build == TRML_BUILD_GOG || older) return mod.hook(tomb::now->hurt_lara, {0x48, 0x89, 0x5C, 0x24, 0x18}, &hurt, &g_hurt);
    return mod.hook(tomb::now->hurt_lara, {0x40, 0x53, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20}, &hurt, &g_hurt);
}

bool hook_fire(trml::Mod& mod) {
    const tomb::Game& g = *tomb::now;
    bool ok = false;                                 // the floor, then flames
    switch (g.bit) {
        case TRML_GAME_TR1:
            ok = mod.hook(g.lava_burn, {0x48, 0x89, 0x4C, 0x24, 0x08}, &lava_burn, &g_lava_burn) &&
                 mod.hook(g.flame_control, {0x40, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x30}, &flame, &g_flame);
            break;
        case TRML_GAME_TR2:
            ok = mod.hook(g.test_triggers, {0x89, 0x54, 0x24, 0x10, 0x55}, &triggers, &g_triggers) &&
                 mod.hook(g.flame_control, {0x40, 0x53, 0x55, 0x57, 0x48, 0x83, 0xEC, 0x30}, &flame, &g_flame);
            break;
        case TRML_GAME_TR3:
            ok = mod.hook(g.test_triggers, {0x89, 0x54, 0x24, 0x10, uint8_t(g.build == TRML_BUILD_GOG ? 0x56 : 0x57)}, &triggers, &g_triggers) &&
                 mod.hook(g.flame_control, {0x48, 0x89, 0x5C, 0x24, 0x10}, &flame, &g_flame);
            break;
    }
    return ok && (!g.lava_fx_control || mod.hook(g.lava_fx_control, {0x48, 0x89, 0x5C, 0x24, 0x10}, &lava_drop, &g_lava_drop)) &&
           (!g.fire_control || mod.hook(g.fire_control, {0x48, 0x89, 0x5C, 0x24, 0x10}, &fire, &g_fire));
}

}  // namespace cheats
