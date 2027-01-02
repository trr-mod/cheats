// Fly Mode, Feather Fall, Sure Footing, Double Jump, Infinite Jump, Infinite Sprint.
#include <algorithm>
#include <cmath>
#include "cheats.h"

namespace cheats {

namespace {

bool airborne(uint8_t* item) { return (at<uint16_t>(item, tomb::ITEM_FLAGS) & tomb::ITEM_AIRBORNE) != 0; }

// ---- Fly Mode ----
// The game's own swimming, without the water; no room is ever made to look like one with water, for other mods and the camera would
// see that. LaraControl makes a swimmer in a dry room fall, but not one with the water status of the old fly cheat: her it takes for
// somebody on her feet, and has the function for those move her. In its place she gets the one for swimmers. In TR2 and 3 that looks
// at how deep the water is, too, and would stop her where there is none: not with the old status, which she has while it does.
// All the rest of the time hers is a swimmer's: pickups and levers in the air work, and a save made now is one of a swimmer, whom
// the game itself lets fall in a dry room. So she does too when the cheat goes off.
// The sounds of swimming are part of its animations: she has the one of gliding, a single still frame, all the time. The bubbles
// are too, also as she turns round or takes something: there are none in a dry room. The speed is ours: she gets going and stops
// sooner than in water. The game draws no air bar meanwhile.
// The Gold Edition calls LaraControl from a function of its own, which gives her a burst of bubbles when she was not under water
// before it and is after it, unless an animation made some meanwhile. To it that is so in every tick she flies: its bubbles are
// dropped, in water too. Those of her animations come while the game moves her.

constexpr int kFlySpeed = 300, kThrust = 15, kBrake = 30;    // (swimming: 200, +8 and -6 a tick; a quarter of it is units a tick)
constexpr int kSwimSpeed = 200, kDrag = 6;                   // what gliding takes from it in every tick, before she moves
bool g_flying = false, g_moved = false;                      // and: the game's function for swimmers runs
void (*g_above_water)(uint8_t*) = nullptr;
void (*g_swim_coll)(uint8_t*, uint8_t*) = nullptr;
void (*g_air_bar)(int) = nullptr;
void (*g_bubbles)(uint8_t*) = nullptr;

// Floating, stroking or gliding: not on her way to something she picks up, a lever or a turn.
bool swims(uint8_t* item) {
    const int16_t state = at<int16_t>(item, tomb::ITEM_STATE);
    return state == tomb::ST_TREAD || state == tomb::ST_SWIM || state == tomb::ST_GLIDE;
}

// From wherever she is into the air, without the splash. A swimmer's position is the middle of her, else it is at her feet.
void take_off(uint8_t* item) {
    int16_t& water = at<int16_t>(info(), tomb::INFO_WATER_STATUS);
    if (water == 1) return;
    if (water != 2) at<int32_t>(item, tomb::ITEM_POS_Y) -= low(at<int16_t>(item, tomb::ITEM_STATE)) ? 128 : 384;
    water = 1;
    pose(item, tomb::ANIM_GLIDE, tomb::ST_GLIDE);
    at<uint16_t>(item, tomb::ITEM_FLAGS) &= static_cast<uint16_t>(~tomb::ITEM_AIRBORNE);
    at<int16_t>(item, tomb::ITEM_SPEED) = at<int16_t>(item, tomb::ITEM_FALL_SPEED) = 0;
    at<int16_t>(item, tomb::ITEM_ROT_X) = at<int16_t>(item, tomb::ITEM_ROT_X + 4) = 0;   // (pitch, roll)
}

bool fly_pre(uint8_t* item) {
    const int here = at<int16_t>(item, tomb::ITEM_ROOM);
    if (here < 0 || here >= global<int16_t>(tomb::now->room_count) || riding()) return false;
    if (tomb::now->info_flags && (at<uint16_t>(info(), tomb::now->info_flags) & tomb::INFO_EXTRA_ANIM)) return false;
    take_off(item);
    int16_t& air = at<int16_t>(info(), tomb::INFO_AIR);
    air = std::max<int16_t>(air, 0x708);
    // Only a swimmer who floats takes things and pulls levers; from there the game goes on with animations of its own.
    const uint32_t keys = global<uint32_t>(tomb::now->input_flags);
    if (swims(item) && at<int16_t>(item, tomb::ITEM_FALL_SPEED) <= 0 && (keys & tomb::IN_ACTION) && !(keys & (tomb::IN_JUMP | tomb::IN_FORWARD)))
        pose(item, tomb::ANIM_TREAD, tomb::ST_TREAD);
    at<int16_t>(info(), tomb::INFO_WATER_STATUS) = 3;
    return true;
}

void above_water(uint8_t* item) {
    if (!g_flying) return g_above_water(item);
    at<int16_t>(info(), tomb::INFO_WATER_STATUS) = 1;
    at<int16_t>(info(), tomb::INFO_CURRENT) = 0;             // (she is not swept along)
    g_moved = true;
    reinterpret_cast<void (*)(uint8_t*)>(base + tomb::now->under_water)(item);
    g_moved = false;
    if (!swims(item) || at<int16_t>(item, tomb::ITEM_HITPOINTS) < 1) return;
    int16_t& hands = at<int16_t>(info(), tomb::INFO_GUN_STATUS);
    if (hands == 1) hands = 0;                               // (as when she floats: they were busy with what she did before)
    // (With Modern Controls the game has made this key of the direction by now. What she bumps into has slowed her down.)
    const bool thrust = (global<uint32_t>(tomb::now->input_flags) & tomb::IN_JUMP) != 0;
    int16_t& speed = at<int16_t>(item, tomb::ITEM_FALL_SPEED);
    const int next = thrust ? std::min(speed + kThrust, kFlySpeed) : std::max(speed - kBrake, 0);
    speed = static_cast<int16_t>(next ? next + kDrag : 0);
    pose(item, tomb::ANIM_GLIDE, tomb::ST_GLIDE);
}

void swim_coll(uint8_t* item, uint8_t* coll) {
    int16_t& water = at<int16_t>(info(), tomb::INFO_WATER_STATUS);
    if (!g_flying || water != 1) return g_swim_coll(item, coll);
    water = 3;
    g_swim_coll(item, coll);
    if (water == 3) water = 1;
}

void air_bar(int percent) {
    if (!g_flying) g_air_bar(percent);
}

void bubbles(uint8_t* item) {
    const uint8_t* rooms = global<uint8_t*>(tomb::now->rooms);
    const int here = at<int16_t>(item, tomb::ITEM_ROOM);
    if (g_flying && item == lara() && rooms && here >= 0 && !(rooms[static_cast<size_t>(here) * tomb::ROOM_SIZE + tomb::ROOM_FLAGS] & 1)) return;
    if (g_flying && item == lara() && !g_moved && tomb::now->build == TRML_BUILD_GOLD) return;
    g_bubbles(item);
}

void fly(uint8_t* item, bool wanted) {
    const bool flew = g_flying;
    g_flying = wanted && fly_pre(item);
    int16_t& speed = at<int16_t>(item, tomb::ITEM_FALL_SPEED);
    if (flew && !g_flying && !on_foot()) speed = std::min<int16_t>(speed, kSwimSpeed);   // (it is what she falls forward with)
}

// ---- Feather Fall ----
// A running jump that lands where it began reaches a fall speed of about 104; at 133 she screams, over 140 she is hurt.

constexpr int kFloatFrom = 110, kFloat = 40, kEase = 8;
bool g_floating = false;

void feather(uint8_t* item) {
    if (!on[FEATHER] || at<int16_t>(item, tomb::ITEM_HITPOINTS) < 1 || !on_foot() || !airborne(item)) {
        g_floating = false;
        return;
    }
    int16_t& fall = at<int16_t>(item, tomb::ITEM_FALL_SPEED);
    g_floating |= fall > kFloatFrom;
    if (g_floating && fall > kFloat) fall = static_cast<int16_t>(std::max(kFloat, fall - kEase));
}

// ---- Sure Footing ----
// The game asks TestLaraSlide whether a slope is too steep: no, never. For most of her movements it also takes steep ground
// ahead for a wall or a drop, which would leave her standing there: not while she is the one being moved.

int (*g_test_slide)(uint8_t*, uint8_t*) = nullptr;
void (*g_coll_info)(uint8_t*, int, int, int, int16_t, int) = nullptr;
bool g_moving_her = false;

int test_slide(uint8_t* item, uint8_t* coll) { return on[FOOTING] ? 0 : g_test_slide(item, coll); }
void coll_info(uint8_t* coll, int x, int y, int z, int16_t room, int height) {
    if (on[FOOTING] && g_moving_her && !riding())
        at<uint16_t>(coll, tomb::COLL_FLAGS) &= static_cast<uint16_t>(~(tomb::COLL_SLOPES_ARE_WALLS | tomb::COLL_SLOPES_ARE_PITS));
    g_coll_info(coll, x, y, z, room, height);
}

void stop_slide(uint8_t* item) {
    const int16_t state = at<int16_t>(item, tomb::ITEM_STATE);
    if ((state != tomb::ST_SLIDE && state != tomb::ST_SLIDE_BACK) || airborne(item)) return;
    pose(item, tomb::ANIM_STOP, tomb::ST_STOP);
    at<int16_t>(item, tomb::ITEM_SPEED) = 0;
}

// ---- Double Jump, Infinite Jump ----

constexpr int16_t kLaunch = -104, kAirSpeed = 40;
bool g_jump_held = false, g_used = false;
int g_air_ticks = 0;

// The way the player pushes, as a yaw: from the camera with Modern Controls, else from where she faces.
bool pushed(uint8_t* item, int16_t* yaw) {
    const uint32_t in = global<uint32_t>(tomb::now->input_flags);
    const auto* axes = &global<int16_t>(tomb::now->input_axes);
    auto axis = [&](uint32_t minus, uint32_t plus, int16_t stick) {
        const bool m = in & minus, p = in & plus;
        return m != p ? (m ? -1.0 : 1.0) : m ? 0.0 : std::clamp(stick / 256.0, -1.0, 1.0);
    };
    const double x = axis(tomb::IN_LEFT, tomb::IN_RIGHT, axes[0]), y = axis(tomb::IN_BACK, tomb::IN_FORWARD, axes[1]);
    if (x == 0 && y == 0) return false;
    uint8_t* table = global<uint8_t*>(tomb::now->iface);
    const bool modern = table && (table[tomb::IFACE_FLAGS] & 2) && at<int32_t>(table, tomb::IFACE_SCHEME) != 3;
    const int from = modern ? global<int16_t>(tomb::now->move_ref_yaw) : at<int16_t>(item, tomb::ITEM_ROT_Y);
    *yaw = static_cast<int16_t>(from + std::lround(std::atan2(x, y) * 32768 / 3.14159265358979323846));
    return true;
}

void jump(uint8_t* item) {
    const bool held = (global<uint32_t>(tomb::now->input_flags) & tomb::IN_JUMP) != 0;
    const bool pressed = held && !g_jump_held, infinite = on[INFINITE_JUMP];
    g_jump_held = held;
    if (!(infinite || on[DOUBLE_JUMP]) || !airborne(item) || !on_foot() || at<int16_t>(item, tomb::ITEM_HITPOINTS) < 1) {
        g_used = false;
        g_air_ticks = 0;
        return;
    }
    ++g_air_ticks;
    if (!pressed || g_air_ticks < (infinite ? 4 : 3) || (!infinite && g_used)) return;   // (not the press she took off with)
    const int16_t state = at<int16_t>(item, tomb::ITEM_STATE);
    const bool forward = state == tomb::ST_FORWARD_JUMP || state == tomb::ST_REACH;
    const bool falling = state == tomb::ST_FAST_FALL || state == tomb::ST_FALL_BACK;
    if (!forward && !falling && !(state >= tomb::ST_BACK_JUMP && state <= tomb::ST_UP_JUMP)) return;   // e.g. a swan dive
    g_used = true;
    g_air_ticks = 0;
    at<int16_t>(item, tomb::ITEM_FALL_SPEED) = kLaunch;
    int16_t yaw = 0;
    const bool push = infinite && pushed(item, &yaw);
    if (falling || (push && !forward)) pose(item, tomb::ANIM_FALL_FORWARD, tomb::ST_FORWARD_JUMP);   // (moves her the way she faces)
    if (push) {
        int16_t& speed = at<int16_t>(item, tomb::ITEM_SPEED);
        speed = std::max(speed, kAirSpeed);
        at<int16_t>(item, tomb::ITEM_ROT_Y) = yaw;
    }
}

// ---- Infinite Sprint ----
// Full again before and after every move: so she never has to stop, and the bar of what is left is not drawn.

void sprint() {
    if (on[SPRINT] && tomb::now->info_sprint) at<int16_t>(info(), tomb::now->info_sprint) = tomb::MAX_SPRINT;
}

}  // namespace

bool in_flight() { return g_flying; }

void move_pre(uint8_t* item) {
    g_moving_her = true;
    const bool alive = at<int16_t>(item, tomb::ITEM_HITPOINTS) > 0;
    jump(item);
    feather(item);
    if (on[FOOTING] && alive && !riding()) stop_slide(item);
    fly(item, on[FLY] && alive);
    sprint();
}

void move_post(uint8_t* item) {
    int16_t& water = at<int16_t>(info(), tomb::INFO_WATER_STATUS);
    if (g_flying && water == 3) water = 1;            // (the game did not get as far as to move her)
    if (g_flying && tomb::now->info_warmth) at<int16_t>(info(), tomb::now->info_warmth) = tomb::MAX_WARMTH;
    feather(item);                                   // (also in the tick she lands in)
    g_moving_her = false;
    sprint();
}

bool hook_flight(trml::Mod& mod) {
    if (!mod.hook(tomb::now->air_bar, {0x48, 0x89, 0x5C, 0x24, 0x10}, &air_bar, &g_air_bar)) trml::log("fly: the air bar will show");
    // (the Gold Edition counts her bubbles: the function begins with a jump to where it does, and ours comes before that)
    const bool gold = tomb::now->build == TRML_BUILD_GOLD;
    const bool ok_bubbles =
        !gold ? mod.hook(tomb::now->bubbles, {0x48, 0x89, 0x5C, 0x24, uint8_t(tomb::now->bit == TRML_GAME_TR3 ? 0x08 : 0x20)}, &bubbles, &g_bubbles)
        : tomb::now->bit == TRML_GAME_TR1 ? mod.hook(tomb::now->bubbles, {0xE9, 0xA5, 0x5C, 0x0F, 0x11}, &bubbles, &g_bubbles)
        : tomb::now->bit == TRML_GAME_TR2 ? mod.hook(tomb::now->bubbles, {0xE9, 0x25, 0xBE, 0x56, 0x12}, &bubbles, &g_bubbles)
        : mod.hook(tomb::now->bubbles, {0xE9, 0xB5, 0x43, 0x6E, 0x00}, &bubbles, &g_bubbles);
    if (!ok_bubbles) trml::log("fly: some bubbles will show");
    const uint8_t kept = tomb::now->bit == TRML_GAME_TR1 ? 0x08 : tomb::now->bit == TRML_GAME_TR2 ? 0x10 : 0x18;   // (where it keeps a register)
    bool ok = mod.hook(tomb::now->above_water, {0x48, 0x89, 0x5C, 0x24, kept}, &above_water, &g_above_water);
    if (tomb::now->bit == TRML_GAME_TR2) ok = ok && mod.hook(tomb::now->swim_coll, {0x40, 0x55, 0x41, 0x54, 0x41, 0x56}, &swim_coll, &g_swim_coll);
    if (tomb::now->bit == TRML_GAME_TR3) ok = ok && mod.hook(tomb::now->swim_coll, {0x48, 0x89, 0x6C, 0x24, 0x18}, &swim_coll, &g_swim_coll);
    return ok;
}

bool hook_slopes(trml::Mod& mod) {
    return mod.hook(tomb::now->coll_info, {0x40, 0x53, 0x55, 0x56, 0x57}, &coll_info, &g_coll_info) &&
           mod.hook(tomb::now->test_slide, {0x40, 0x53, 0x44, 0x0F, 0xBE, 0x9A, 0x88, 0x00, 0x00, 0x00}, &test_slide, &g_test_slide);
}

}  // namespace cheats
