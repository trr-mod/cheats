// Fly Mode, Feather Fall, Sure Footing, Double Jump, Infinite Jump, Infinite Sprint.
#include <algorithm>
#include <cmath>
#include <vector>
#include "cheats.h"

namespace cheats {

namespace {

bool airborne(uint8_t* item) { return (at<uint16_t>(item, tomb::ITEM_FLAGS) & tomb::ITEM_AIRBORNE) != 0; }

// ---- Fly Mode ----
// She swims wherever the room she is in has the water flag. It is set only while the game moves her, so everything else sees
// the room as it is. When the cheat goes off the game itself lets her fall.
// TR2 and 3 also look at how deep the water is, and stop her at the border of a room without any: there all the rooms have the
// flag meanwhile. Wading and swimming at the surface it would lift her to the top of all that water: she dives first. In a swamp of TR3
// nobody swims: meanwhile it is none.

struct Wet { int room, twin; uint8_t* sectors; uint16_t was; };    // a room given the flag, known by its sectors; as it was
std::vector<Wet> g_wet;
uint8_t* g_rooms = nullptr;

uint8_t* room(int n) { return g_rooms + static_cast<size_t>(n) * tomb::ROOM_SIZE; }

void flood(int n) {
    uint16_t& flags = at<uint16_t>(room(n), tomb::ROOM_FLAGS);
    const auto was = static_cast<uint16_t>(flags & (1 | tomb::now->swamp));
    if (was == 1) return;                            // real water
    flags = static_cast<uint16_t>((flags & ~tomb::now->swamp) | 1);
    g_wet.push_back({n, at<int16_t>(room(n), tomb::ROOM_FLIPPED), at<uint8_t*>(room(n), tomb::ROOM_SECTORS), was});
}

void dive(uint8_t* item) {
    int16_t& water = at<int16_t>(info(), tomb::INFO_WATER_STATUS);
    if (water != 2 && water != 4) return;
    water = 1;
    pose(item, tomb::ANIM_TREAD, tomb::ST_TREAD);
    at<uint16_t>(item, tomb::ITEM_FLAGS) &= static_cast<uint16_t>(~tomb::ITEM_AIRBORNE);
    at<int16_t>(item, tomb::ITEM_SPEED) = at<int16_t>(item, tomb::ITEM_FALL_SPEED) = 0;
}

void fly_pre(uint8_t* item) {
    g_rooms = global<uint8_t*>(tomb::now->rooms);
    const int count = global<int16_t>(tomb::now->room_count), here = at<int16_t>(item, tomb::ITEM_ROOM);
    if (!g_rooms || here < 0 || here >= count || riding()) return;
    int16_t& air = at<int16_t>(info(), tomb::INFO_AIR);
    air = std::max<int16_t>(air, 0x708);
    if (tomb::now->info_warmth) at<int16_t>(info(), tomb::now->info_warmth) = tomb::MAX_WARMTH;
    if (!tomb::now->wades) return flood(here);
    dive(item);
    for (int n = 0; n < count; ++n) flood(n);
}

// A trigger she stepped on may have swapped a room with its flip-map twin meanwhile: the flag went with it.
void fly_post() {
    for (const Wet& w : g_wet)
        for (const int n : {w.room, w.twin})
            if (n >= 0 && at<uint8_t*>(room(n), tomb::ROOM_SECTORS) == w.sectors) {
                uint16_t& flags = at<uint16_t>(room(n), tomb::ROOM_FLAGS);
                flags = static_cast<uint16_t>((flags & ~1u) | w.was);
                break;
            }
    g_wet.clear();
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

void move_pre(uint8_t* item) {
    g_moving_her = true;
    const bool alive = at<int16_t>(item, tomb::ITEM_HITPOINTS) > 0;
    jump(item);
    feather(item);
    if (on[FOOTING] && alive && !riding()) stop_slide(item);
    if (on[FLY] && alive) fly_pre(item);
    sprint();
}

void move_post(uint8_t* item) {
    fly_post();
    feather(item);                                   // (also in the tick she lands in)
    g_moving_her = false;
    sprint();
}

bool hook_slopes(trml::Mod& mod) {
    return mod.hook(tomb::now->coll_info, {0x40, 0x53, 0x55, 0x56, 0x57}, &coll_info, &g_coll_info) &&
           mod.hook(tomb::now->test_slide, {0x40, 0x53, 0x44, 0x0F, 0xBE, 0x9A, 0x88, 0x00, 0x00, 0x00}, &test_slide, &g_test_slide);
}

}  // namespace cheats
