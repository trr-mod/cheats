// The cheats mod, through the two functions the loader calls: cheats_test <the game: 1, 2, 3>, on memory laid out like the game's,
// with functions of our own where it hooks or calls the game's. With "real" after it: on a copy of the game's own DLL, with the
// loader's hooks and the game's own functions.
// Some checks follow Tomb Raider Remastered Remastered (test/giveall_test.cpp, noslide_hitfx_test.cpp; linerec, MIT).
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../src/cheats.h"
#include "build.h"
#include "check.h"
#include "hook.h"

using namespace cheats;

extern "C" const TrmlModInfo* trml_mod_info(void);
extern "C" int trml_mod_init(const TrmlHost*, TrmlMod*);

// ---- a loader of our own ----

struct FakeRow {
    TrmlRow row;
    double value;
    bool enabled = true;
    std::string text;
};
static std::map<std::string, FakeRow> g_rows;
static TrmlTickFn g_tick = nullptr;
static uint8_t* g_base = nullptr;
static std::map<uint32_t, const void*> g_hooks;     // the cheats' functions
static std::map<uint32_t, void*> g_originals;       // what they are told the game's are (not in "real")
static uint32_t g_refused = 0;                      // a hook that does not go in
static bool g_real = false;
static uint32_t g_build = TRML_BUILD_STEAM;         // Steam's game, GOG's or the Gold Edition's: that of the DLL build.ps1 has found
static uint32_t where(uint32_t steam, uint32_t gog, uint32_t gold) {   // a place in the game's DLL (the Gold Edition's TR1: as Steam's)
    return g_build == TRML_BUILD_GOLD ? gold : g_build == TRML_BUILD_GOG ? gog : steam;
}
static std::string g_heard;

static int host_hook(TrmlMod*, uint32_t rva, const uint8_t* expect, int32_t size, const void* fn, void** original, int32_t result) {
    if (rva == g_refused) return 0;
    if (g_real) return patch_entry(g_base + rva, expect, static_cast<size_t>(size), fn, original, result);
    CHECK(g_originals.count(rva) == 1 && g_hooks.insert({rva, fn}).second);
    *original = g_originals[rva];
    return 1;
}
static const TrmlHost kHost = {
    sizeof(TrmlHost), TRML_API,
    [](TrmlMod*, const char* t) { printf("    log: %s\n", t); },
    [](TrmlMod*, const char*, const char*, int32_t accent) { CHECK(accent == TRML_CRIMSON); return 1; },
    [](TrmlMod*, const TrmlRow* r) {
        if (r->kind == TRML_HEADING) return 1;
        CHECK((r->kind == TRML_TOGGLE) == ((r->flags & TRML_SESSION) != 0) && r->value == 0);   // off, and never saved
        g_rows[r->id] = {*r, r->value, true, ""};
        return 1;
    },
    [](TrmlMod*, const char* id) { return g_rows.at(id).value; },
    [](TrmlMod*, const char* id, double v) { g_rows.at(id).value = v; return 1; },
    [](TrmlMod*, const char* id, const char* t) { g_rows.at(id).text = t; return 1; },
    [](TrmlMod*, const char* id, int e) { g_rows.at(id).enabled = e != 0; return 1; },
    [](TrmlMod*, TrmlTickFn f, void*) { g_tick = f; return 1; },
    [] { return 1; },
    [] { return tomb::now->bit; },
    [] { return g_base; },
    [] { return "en"; },
    [](TrmlMod*, const TrmlView*) { return 0; },
    [](TrmlMod*, const char*, int) { return 0; },
    [](TrmlMod*, const char*, char*, int) { return 0; },
    nullptr,                                        // (every hook of the cheats is an ordinary function: hook_kept)
    [](TrmlMod*, const char* en) { return en; },
    nullptr, nullptr, nullptr, nullptr,
    [] { return g_build; },
    host_hook};

template <class F> static F* hook(uint32_t rva) { return reinterpret_cast<F*>(const_cast<void*>(g_hooks.at(rva))); }
static void press(const char* id) {
    const TrmlRow& r = g_rows.at(id).row;
    r.on_press(r.user, id);
}
static void only(std::initializer_list<const char*> ids) {
    for (auto& [id, r] : g_rows)
        if (r.row.kind == TRML_TOGGLE) r.value = 0;
    for (const char* id : ids) g_rows.at(id).value = 1;
}

// ---- the game's memory ----

// Some objects by their numbers in each game; `left` is one that Give Items leaves alone.
static struct { int pistols, shotgun, uzis, uzi_ammo, medi, big_medi, key1, puzzle1, left; } O = {84, 85, 87, 91, 93, 94, 129, 110, 143};
// Places in the game's DLL that only this test needs: two functions that play a sound, the array of effects, the next free one,
// the count of what is in the inventory's main ring, the tick counter by which flames smoke, and the array of meshes, from which
// she gets her holsters (0: not needed). Steam's: main puts GOG's and the Gold Edition's here.
static struct { uint32_t sound1, sound2, effects, free_effect, ring, ticks, meshes; } P = {0x88480, 0x88E80, 0x41AB68, 0x3EF3AC, 0, 0, 0};
constexpr int kAnims = 300;

static std::vector<uint8_t> g_items(40 * tomb::ITEM_STRIDE), g_rooms(4 * tomb::ROOM_SIZE), g_anims(kAnims * tomb::ANIM_STRIDE);
static std::vector<uint8_t> g_sectors[4];
static uint16_t g_floor_data[8] = {0, 0x8001, 1, 0x8001, 0};      // [1] a way into room 1, [3] into room 0
static uint8_t g_table[0x1000];
static uint8_t* g_her = g_items.data();

static uint8_t* item_at(int n) { return g_items.data() + static_cast<size_t>(n) * tomb::ITEM_STRIDE; }
static uint8_t* room_at(int n) { return g_rooms.data() + static_cast<size_t>(n) * tomb::ROOM_SIZE; }
static int16_t& her(uint32_t field) { return at<int16_t>(g_her, field); }
static uint16_t& her_flags() { return at<uint16_t>(g_her, tomb::ITEM_FLAGS); }
static int16_t& her_info(uint32_t field) { return at<int16_t>(g_base + tomb::now->lara_info, field); }
static uint16_t& room_flags(int n) { return at<uint16_t>(room_at(n), tomb::ROOM_FLAGS); }
template <class T> static T& mem(uint32_t rva) { return at<T>(g_base, rva); }

static void game_memory() {
    if (tomb::now->info_vehicle) her_info(tomb::now->info_vehicle) = -1;
    mem<uint8_t*>(tomb::now->lara_item) = g_her;
    mem<uint8_t*>(tomb::now->items) = g_items.data();
    mem<uint8_t*>(tomb::now->rooms) = g_rooms.data();
    mem<int16_t>(tomb::now->room_count) = 4;
    mem<uint8_t*>(tomb::now->anims) = g_anims.data();
    mem<uint16_t*>(tomb::now->floor_data) = g_floor_data;
    mem<uint8_t*>(tomb::now->iface) = g_table;
    for (int i = 0; i < kAnims; ++i) at<int16_t>(g_anims.data(), i * tomb::ANIM_STRIDE + tomb::ANIM_FIRST_FRAME) = static_cast<int16_t>(1000 + i);
    for (int r = 0; r < 4; ++r) {                    // 4 x 4 sectors, a floor at 0, walls round it
        g_sectors[r].assign(16 * tomb::SECTOR_STRIDE, 0);
        for (int k = 0; k < 16; ++k) {
            uint8_t* s = g_sectors[r].data() + k * tomb::SECTOR_STRIDE;
            const bool wall = k / 4 == 0 || k / 4 == 3 || k % 4 == 0 || k % 4 == 3;
            s[tomb::SECTOR_PIT] = s[tomb::SECTOR_SKY] = 255;
            s[tomb::SECTOR_FLOOR] = wall ? uint8_t(-127) : 0;
            s[tomb::SECTOR_CEILING] = wall ? uint8_t(-127) : uint8_t(-16);
        }
        at<uint8_t*>(room_at(r), tomb::ROOM_SECTORS) = g_sectors[r].data();
        at<int16_t>(room_at(r), tomb::ROOM_NX) = at<int16_t>(room_at(r), tomb::ROOM_NZ) = 4;
        at<int16_t>(room_at(r), tomb::ROOM_FLIPPED) = at<int16_t>(room_at(r), tomb::ROOM_ITEM_LIST) = -1;
    }
}
static void stand() {                                // on the floor of room 0, well, at rest
    memset(g_her, 0, tomb::ITEM_STRIDE);
    her(tomb::ITEM_HITPOINTS) = 1000;
    her(tomb::ITEM_STATE) = her(tomb::ITEM_STATE + 2) = tomb::ST_STOP;
    her(tomb::ITEM_ANIM) = tomb::ANIM_STOP;
    at<int32_t>(g_her, tomb::ITEM_POS_X) = at<int32_t>(g_her, tomb::ITEM_POS_Z) = 1536;
    her_info(tomb::INFO_WATER_STATUS) = her_info(tomb::INFO_GUN_STATUS) = 0;
    her_info(tomb::INFO_AIR) = 0x708;
    mem<uint32_t>(tomb::now->input_flags) = 0;
    mem<int32_t>(tomb::now->input_axes) = 0;
}
static void in_the_air(int16_t state, int16_t fall = 0) {
    stand();
    her_flags() = tomb::ITEM_AIRBORNE;
    her(tomb::ITEM_STATE) = her(tomb::ITEM_STATE + 2) = state;
    her(tomb::ITEM_ANIM) = 99;
    her(tomb::ITEM_FALL_SPEED) = fall;
}
template <class F> static void tick(F game) {
    g_tick(nullptr, TRML_TICK_PRE);
    game();
    g_tick(nullptr, TRML_TICK_POST);
}
static void tick() { tick([] {}); }
static bool posed(int16_t anim, int16_t state) {
    return her(tomb::ITEM_ANIM) == anim && her(tomb::ITEM_FRAME) == 1000 + anim && her(tomb::ITEM_STATE) == state && her(tomb::ITEM_STATE + 2) == state;
}

// ---- the cheats one by one ----

static void protection() {
    stand();
    only({});
    tick([] { her(tomb::ITEM_HITPOINTS) = 300; });
    CHECK(her(tomb::ITEM_HITPOINTS) == 300);
    tick([] { her(tomb::ITEM_HITPOINTS) = -1; });
    only({"god"});
    tick();
    CHECK(her(tomb::ITEM_HITPOINTS) == -1);           // dead before it came on

    stand();
    tick([] { CHECK(her(tomb::ITEM_HITPOINTS) == 1000); her(tomb::ITEM_HITPOINTS) = 300; });
    CHECK(her(tomb::ITEM_HITPOINTS) == 1000);
    tick([] {                                        // spikes, as she runs
        her(tomb::ITEM_HITPOINTS) = -1;
        her(tomb::ITEM_ANIM) = 149;
        her(tomb::ITEM_SPEED) = 47;
        her_info(tomb::INFO_GUN_STATUS) = 1;
    });
    CHECK(her(tomb::ITEM_HITPOINTS) == 1000 && posed(tomb::ANIM_STOP, tomb::ST_STOP) && her(tomb::ITEM_SPEED) == 0);
    CHECK(her_info(tomb::INFO_GUN_STATUS) == 0);
    her(tomb::ITEM_HITPOINTS) = 0;                    // a boulder, between two of her moves
    her(tomb::ITEM_ANIM) = 139;
    tick([] { CHECK(her(tomb::ITEM_HITPOINTS) == 1000 && posed(tomb::ANIM_STOP, tomb::ST_STOP)); });
    in_the_air(tomb::ST_FORWARD_JUMP);
    tick([] { her(tomb::ITEM_HITPOINTS) = -1; her(tomb::ITEM_STATE + 2) = tomb::ST_DEATH; });
    CHECK(her(tomb::ITEM_HITPOINTS) == 1000 && posed(tomb::ANIM_FALL_FORWARD, tomb::ST_FORWARD_JUMP) && (her_flags() & tomb::ITEM_AIRBORNE));
    stand();
    her_info(tomb::INFO_WATER_STATUS) = 1;
    tick([] { her(tomb::ITEM_HITPOINTS) = -1; });
    CHECK(her(tomb::ITEM_HITPOINTS) == 1000 && her(tomb::ITEM_FRAME) == 0);

    // Hurt already as it comes on: she keeps what she has, no more and no less.
    auto& clock = mem<int32_t>(tomb::now->level_timer);
    auto hurt = [&](int16_t points) {
        stand();
        only({});
        her(tomb::ITEM_HITPOINTS) = points;
        tick();
        only({"god"});
        ++clock;
        tick();
        return her(tomb::ITEM_HITPOINTS) == points;
    };
    CHECK(hurt(300));
    tick([] { her(tomb::ITEM_HITPOINTS) -= 50; });
    CHECK(her(tomb::ITEM_HITPOINTS) == 300);
    her(tomb::ITEM_HITPOINTS) = 100;                  // an enemy, between two of her moves
    tick([] { CHECK(her(tomb::ITEM_HITPOINTS) == 300); });
    for (const int16_t left : {0, -1, -400}) {
        her(tomb::ITEM_HITPOINTS) = left;
        tick([] { CHECK(her(tomb::ITEM_HITPOINTS) == 300); });
        tick([&] { her(tomb::ITEM_HITPOINTS) = left; her(tomb::ITEM_STATE) = tomb::ST_DEATH; });
        CHECK(her(tomb::ITEM_HITPOINTS) == 300 && posed(tomb::ANIM_STOP, tomb::ST_STOP));
    }
    her(tomb::ITEM_ANIM) = 0;                         // running, and out of hit points in every tick: she runs on
    her(tomb::ITEM_STATE) = her(tomb::ITEM_STATE + 2) = 1;
    her(tomb::ITEM_SPEED) = 47;
    tick();
    for (int i = 0; i < 5; ++i) {
        her(tomb::ITEM_HITPOINTS) = -5;
        tick([] { CHECK(her(tomb::ITEM_HITPOINTS) == 300); her(tomb::ITEM_HITPOINTS) = -5; });
        CHECK(her(tomb::ITEM_HITPOINTS) == 300 && her(tomb::ITEM_ANIM) == 0 && her(tomb::ITEM_STATE) == 1 && her(tomb::ITEM_SPEED) == 47);
    }
    her(tomb::ITEM_HITPOINTS) += 500;                 // a medipack
    tick([] { her(tomb::ITEM_HITPOINTS) -= 200; });
    CHECK(her(tomb::ITEM_HITPOINTS) == 800);
    only({});                                        // off: she is hurt again; on: from there
    tick([] { her(tomb::ITEM_HITPOINTS) -= 200; });
    only({"god"});
    tick([] { her(tomb::ITEM_HITPOINTS) -= 200; });
    CHECK(her(tomb::ITEM_HITPOINTS) == 600);
    for (const int32_t to : {5000, 200, 0}) {        // a save from later, one from earlier, the level again: with less
        CHECK(hurt(900));
        clock = to;
        her(tomb::ITEM_HITPOINTS) = 250;
        tick([] { CHECK(her(tomb::ITEM_HITPOINTS) == 250); her(tomb::ITEM_HITPOINTS) = -1; });
        CHECK(her(tomb::ITEM_HITPOINTS) == 250);
    }
    clock += 1000;                                   // the clock went on in the inventory, just as something killed her
    her(tomb::ITEM_HITPOINTS) = -1;
    tick();
    CHECK(her(tomb::ITEM_HITPOINTS) == 250);
    clock = 0;
    tick();

    stand();
    only({});
    her_info(tomb::INFO_AIR) = 100;
    tick();
    CHECK(her_info(tomb::INFO_AIR) == 100);
    only({"air"});
    tick();
    CHECK(her_info(tomb::INFO_AIR) == 0x708);
    her_info(tomb::INFO_AIR) = 0xA8C;                 // the game's other setting: learned
    tick([] { her_info(tomb::INFO_AIR) -= 1; });
    tick([] { CHECK(her_info(tomb::INFO_AIR) == 0xA8C); });
}

static void only_in_tr3() {
    const tomb::Game& g = *tomb::now;
    if (g.bit != TRML_GAME_TR3) {
        CHECK(!g.info_poison && !g.info_electric && !g.info_warmth && !g.info_sprint && !g_rows.count("sprint") && !g_rows.count("sprint_key"));
        return;
    }
    for (const bool on : {false, true}) {            // poisoned, chilled
        stand();
        only({});
        if (on) only({"god", "air"});
        her_info(g.info_poison) = 0x40;
        her_info(g.info_warmth) = 7;
        tick();
        CHECK(her_info(g.info_poison) == (on ? 0 : 0x40) && her_info(g.info_warmth) == (on ? 0x258 : 7));
    }
    only({"god"});                                   // electrocuted, on all fours in a low passage; then on her feet
    for (const int16_t state : {tomb::ST_CRAWL, tomb::ST_CROUCH, tomb::ST_CRAWL_BACK, tomb::ST_STOP}) {
        stand();
        her(tomb::ITEM_STATE) = state;
        tick();
        tick([] {
            her(tomb::ITEM_HITPOINTS) = 0;
            her(tomb::ITEM_STATE) = 8;
            her_info(tomb::now->info_electric) = 1;
        });
        CHECK(her(tomb::ITEM_HITPOINTS) == 1000 && her_info(g.info_electric) == 0);
        CHECK(state == tomb::ST_STOP ? posed(tomb::ANIM_STOP, tomb::ST_STOP) : posed(tomb::ANIM_CROUCH, tomb::ST_CROUCH));
    }
    only({"fly"});                                   // a swamp does not hold her; the cold does nothing, and its bar does not show
    for (const uint16_t swamp : {0x80, 0x81, 0xC0}) {
        stand();
        room_flags(0) = swamp;
        tick([&] {
            CHECK(room_flags(0) == swamp && her_info(tomb::INFO_WATER_STATUS) == 3);
            her_info(tomb::now->info_warmth) = 7;
        });
        CHECK(room_flags(0) == swamp && her_info(g.info_warmth) == 0x258);
    }
    room_flags(0) = 0;
    her_info(g.info_poison) = her_info(g.info_warmth) = 0;

    int16_t& left = her_info(g.info_sprint);         // sprinting: 1 a tick
    for (const bool on : {false, true}) {
        stand();
        only({});
        if (on) only({"sprint"});
        left = 3;
        for (int i = 0; i < 200; ++i) {
            tick([&] { CHECK(!on || left == 120); if (left) --left; });
            CHECK(left == (on ? 120 : std::max(2 - i, 0)));
        }
    }
    only({});
    tick();
}

// What the game does with a swimmer (here: the drag).
static int g_bars = 0, g_walks = 0, g_bubbles_made = 0;
static int g_status_seen = 0;                        // the water status while it looks for what is around her
static bool g_breathes = false;                      // an animation of hers makes bubbles while the game moves her
static void fake_under_water(uint8_t* item) {
    CHECK(her_info(tomb::INFO_WATER_STATUS) == 1);
    if (g_breathes) hook<void(uint8_t*)>(tomb::now->bubbles)(item);
    at<int16_t>(item, tomb::ITEM_FALL_SPEED) = std::max<int16_t>(0, at<int16_t>(item, tomb::ITEM_FALL_SPEED) - 6);
}
static void swim_tick() {                            // (no room looks wet, whoever looks; LaraControl then takes her for a walker)
    tick([] {
        CHECK(room_flags(her(tomb::ITEM_ROOM)) == 0 && her_info(tomb::INFO_WATER_STATUS) == 3);
        her_info(tomb::INFO_WATER_STATUS) = 0;
        hook<void(uint8_t*)>(tomb::now->above_water)(g_her);
        CHECK(her_info(tomb::INFO_WATER_STATUS) == 1);
    });
}

static void flying() {
    stand();
    only({});
    tick([] { CHECK(room_flags(0) == 0 && her_info(tomb::INFO_WATER_STATUS) == 0); });
    room_flags(0) = 0x40;
    only({"fly"});
    her_info(tomb::INFO_AIR) = 5;
    her_info(tomb::INFO_GUN_STATUS) = 1;
    her(tomb::ITEM_SPEED) = 20;
    // Off the ground, no splash; the rooms stay as they are; a swimmer again after the tick, however far the game got in it.
    tick([&] {
        CHECK(room_flags(0) == 0x40 && room_flags(1) == 0 && her_info(tomb::INFO_AIR) == 0x708 && her_info(tomb::INFO_WATER_STATUS) == 3);
        CHECK(posed(tomb::ANIM_GLIDE, tomb::ST_GLIDE) && at<int32_t>(g_her, tomb::ITEM_POS_Y) == -384 && her(tomb::ITEM_SPEED) == 0);
        her(tomb::ITEM_ROOM) = 1;                    // through a door meanwhile
    });
    CHECK(room_flags(0) == 0x40 && room_flags(1) == 0 && her_info(tomb::INFO_WATER_STATUS) == 1);
    her(tomb::ITEM_ROOM) = 0;
    room_flags(0) = 0;
    for (const int16_t water : {2, 4, 0}) {          // from the surface, wading, in the middle of a jump
        in_the_air(tomb::ST_FORWARD_JUMP, 90);
        her_info(tomb::INFO_WATER_STATUS) = water;
        tick([&] { CHECK(her_info(tomb::INFO_WATER_STATUS) == 3 && posed(tomb::ANIM_GLIDE, tomb::ST_GLIDE)); });
        CHECK(her(tomb::ITEM_FALL_SPEED) == 0 && !(her_flags() & tomb::ITEM_AIRBORNE) && at<int32_t>(g_her, tomb::ITEM_POS_Y) == (water == 2 ? 0 : -384));
    }
    if (tomb::now->bit == TRML_GAME_TR3) {           // out of a low passage: not into its ceiling
        stand();
        her(tomb::ITEM_STATE) = tomb::ST_CRAWL;
        tick();
        CHECK(at<int32_t>(g_her, tomb::ITEM_POS_Y) == -128);
    }
    if (!g_real) {                                   // what comes of it while the game moves her
        static const auto bar = hook<void(int)>(tomb::now->air_bar);
        stand();
        her_info(tomb::INFO_GUN_STATUS) = 1;
        her_info(tomb::INFO_CURRENT) = 3;
        swim_tick();
        CHECK(her_info(tomb::INFO_GUN_STATUS) == 0 && her_info(tomb::INFO_CURRENT) == 0);
        const int bars = g_bars;
        bar(100);
        CHECK(g_bars == bars);
        mem<uint32_t>(tomb::now->input_flags) = tomb::IN_JUMP;
        std::vector<int> speeds;
        for (int i = 0; i < 40; ++i) {
            swim_tick();
            speeds.push_back(her(tomb::ITEM_FALL_SPEED) - 6);
            CHECK(posed(tomb::ANIM_GLIDE, tomb::ST_GLIDE));
        }
        CHECK(speeds[0] == 15 && speeds[1] == 30 && speeds[19] == 300 && speeds[39] == 300);
        mem<uint32_t>(tomb::now->input_flags) = 0;
        for (int i = 0; i < 10; ++i) swim_tick();
        CHECK(her(tomb::ITEM_FALL_SPEED) == 0);
        mem<uint32_t>(tomb::now->input_flags) = tomb::IN_ACTION;   // at rest she can take something; the pose is only for that
        tick([] {
            CHECK(posed(tomb::ANIM_TREAD, tomb::ST_TREAD));
            hook<void(uint8_t*)>(tomb::now->above_water)(g_her);
        });
        CHECK(posed(tomb::ANIM_GLIDE, tomb::ST_GLIDE));
        for (const uint32_t way : {tomb::IN_JUMP, tomb::IN_FORWARD}) {   // on her way already: no stroke to begin with
            mem<uint32_t>(tomb::now->input_flags) = tomb::IN_ACTION | way;
            her(tomb::ITEM_FALL_SPEED) = 0;
            tick([] { CHECK(posed(tomb::ANIM_GLIDE, tomb::ST_GLIDE)); });
        }
        const auto bubble = hook<void(uint8_t*)>(tomb::now->bubbles);
        bubble(g_her);
        CHECK(g_bubbles_made == 0);
        bubble(item_at(9));                          // a diver's
        room_flags(0) = 1;                           // and hers in real water
        if (g_build == TRML_BUILD_GOLD) {
            // The Gold Edition makes some of its own after LaraControl when she was not under water before it, which to it is so
            // in every tick she flies: those are dropped. Not the ones of her animations, which come while the game moves her.
            bubble(g_her);
            CHECK(g_bubbles_made == 1);
            g_breathes = true;
            tick([] { hook<void(uint8_t*)>(tomb::now->above_water)(g_her); });
            g_breathes = false;
        } else {
            bubble(g_her);
        }
        CHECK(g_bubbles_made == 2);
        room_flags(0) = 0;
        her(tomb::ITEM_STATE) = 39;                  // and is left alone while she does
        her(tomb::ITEM_ANIM) = 130;
        swim_tick();
        CHECK(her(tomb::ITEM_STATE) == 39 && her(tomb::ITEM_ANIM) == 130);
        if (tomb::now->swim_coll) {
            const auto coll = hook<void(uint8_t*, uint8_t*)>(tomb::now->swim_coll);
            coll(g_her, nullptr);
            CHECK(g_status_seen == 3 && her_info(tomb::INFO_WATER_STATUS) == 1);
            only({});
            tick();
            coll(g_her, nullptr);
            CHECK(g_status_seen == 1);
        }
        only({"fly"});                               // off: she falls no faster than a swimmer does, and swims in water as ever
        tick();
        her(tomb::ITEM_FALL_SPEED) = 306;
        only({});
        tick([] { CHECK(room_flags(0) == 0 && her(tomb::ITEM_FALL_SPEED) == 200); });
        her_info(tomb::INFO_CURRENT) = 3;
        her(tomb::ITEM_STATE) = tomb::ST_SWIM;
        const int walks = g_walks;
        tick([] { hook<void(uint8_t*)>(tomb::now->above_water)(g_her); });
        CHECK(g_walks == walks + 1 && her(tomb::ITEM_STATE) == tomb::ST_SWIM && her(tomb::ITEM_FALL_SPEED) == 200 && her_info(tomb::INFO_CURRENT) == 3);
        her_info(tomb::INFO_CURRENT) = 0;
        bar(100);
        CHECK(g_bars == bars + 1);
        only({"fly"});
    }
    stand();
    her(tomb::ITEM_HITPOINTS) = 0;
    tick([] { CHECK(room_flags(0) == 0); });         // dead: the game goes its own way
    her(tomb::ITEM_HITPOINTS) = 1000;
    her(tomb::ITEM_ROOM) = 77;
    tick();                                          // (no such room)
    CHECK(her_info(tomb::INFO_WATER_STATUS) == 0);
    stand();
}

static void vehicles() {                             // she rides item 5: nothing moves her but the vehicle
    if (!tomb::now->info_vehicle) return;
    her_info(tomb::now->info_vehicle) = 5;
    only({"god", "fly", "feather", "footing", "double_jump", "infinite_jump"});
    in_the_air(tomb::ST_SLIDE, 150);
    for (const uint32_t keys : {0u, 0u, 0u, 0u, 0u, tomb::IN_JUMP}) {
        mem<uint32_t>(tomb::now->input_flags) = keys;
        tick([] { CHECK(room_flags(0) == 0); });
    }
    CHECK(her(tomb::ITEM_FALL_SPEED) == 150 && her(tomb::ITEM_STATE) == tomb::ST_SLIDE);
    her_flags() = 0;
    tick([] { her(tomb::ITEM_HITPOINTS) = -1; her(tomb::ITEM_STATE + 2) = tomb::ST_DEATH; });
    CHECK(her(tomb::ITEM_HITPOINTS) == 1000 && her(tomb::ITEM_ANIM) == 99);
    her_info(tomb::now->info_vehicle) = -1;
    // A shark has her: she is let go.
    stand();
    her_info(tomb::INFO_WATER_STATUS) = 1;
    only({"god"});
    her_info(tomb::INFO_AIR) = 900;
    tick();
    her_info(tomb::now->info_flags) = 0x15;
    tick([] { her(tomb::ITEM_HITPOINTS) = her_info(tomb::INFO_AIR) = -1; });
    CHECK(posed(tomb::ANIM_TREAD, tomb::ST_TREAD) && her_info(tomb::now->info_flags) == 0x11 && her_info(tomb::INFO_AIR) == 900);
    // Wading she is on her feet.
    stand();
    her_info(tomb::INFO_WATER_STATUS) = 4;
    only({"god"});
    tick([] { her(tomb::ITEM_HITPOINTS) = -1; her(tomb::ITEM_STATE) = tomb::ST_DEATH; });
    CHECK(posed(tomb::ANIM_STOP, tomb::ST_STOP));
    her_info(tomb::now->info_flags) = 0;
    stand();
    tick();
}

static void falling() {
    only({});
    in_the_air(tomb::ST_FORWARD_JUMP, 120);
    tick();
    CHECK(her(tomb::ITEM_FALL_SPEED) == 120);
    only({"feather"});
    in_the_air(tomb::ST_FORWARD_JUMP, 104);
    tick();
    CHECK(her(tomb::ITEM_FALL_SPEED) == 104);         // an ordinary jump
    int most = 0;
    for (int i = 0; i < 200; ++i) {
        tick([] { her(tomb::ITEM_FALL_SPEED) += 6; });
        most = std::max<int>(most, her(tomb::ITEM_FALL_SPEED));
    }
    CHECK(most < 133 && her(tomb::ITEM_FALL_SPEED) == 40);
    tick([] { her_flags() = 0; her(tomb::ITEM_FALL_SPEED) = 0; });
    in_the_air(tomb::ST_FORWARD_JUMP, 104);           // the next jump is one again
    tick();
    CHECK(her(tomb::ITEM_FALL_SPEED) == 104);
}

static void slopes() {
    stand();
    auto sliding = [](int16_t state, uint16_t flags) {
        stand();
        her(tomb::ITEM_STATE) = state;
        her(tomb::ITEM_SPEED) = 30;
        her_flags() = flags;
        tick();
        return her(tomb::ITEM_STATE) == state && her(tomb::ITEM_SPEED) == 30;
    };
    only({});
    CHECK(sliding(tomb::ST_SLIDE, 0));
    only({"footing"});
    CHECK(sliding(tomb::ST_SLIDE, tomb::ITEM_AIRBORNE));
    CHECK(!sliding(tomb::ST_SLIDE, 0) && posed(tomb::ANIM_STOP, tomb::ST_STOP) && her(tomb::ITEM_SPEED) == 0);
    CHECK(!sliding(tomb::ST_SLIDE_BACK, 0) && posed(tomb::ANIM_STOP, tomb::ST_STOP));
}

static void jumps() {
    auto& keys = mem<uint32_t>(tomb::now->input_flags);
    auto* axes = &mem<int16_t>(tomb::now->input_axes);
    auto wait = [&](int n, uint32_t held = 0) { keys = held; while (n--) tick(); };
    auto jumped = [&](uint32_t with = 0) {           // a press of jump
        her(tomb::ITEM_FALL_SPEED) = 50;
        keys = tomb::IN_JUMP | with;
        tick();
        const bool did = her(tomb::ITEM_FALL_SPEED) == -104;
        keys = with;
        tick();
        return did;
    };
    only({});
    in_the_air(tomb::ST_FORWARD_JUMP);
    wait(5);
    CHECK(!jumped());
    only({"double_jump"});
    in_the_air(tomb::ST_FORWARD_JUMP);
    wait(5, tomb::IN_JUMP);                           // still the press she took off with
    CHECK(her(tomb::ITEM_FALL_SPEED) == 0);
    wait(1);
    CHECK(jumped() && her(tomb::ITEM_ANIM) == 99);
    wait(5);
    CHECK(!jumped());                                // once
    stand();
    wait(1);
    in_the_air(tomb::ST_FAST_FALL);
    wait(5);
    CHECK(jumped() && posed(tomb::ANIM_FALL_FORWARD, tomb::ST_FORWARD_JUMP));
    stand();
    wait(1);
    in_the_air(52);                                  // a swan dive
    wait(5);
    CHECK(!jumped());
    in_the_air(tomb::ST_FORWARD_JUMP);
    her_info(tomb::INFO_WATER_STATUS) = 1;
    wait(5);
    CHECK(!jumped());

    only({"infinite_jump"});
    in_the_air(tomb::ST_FORWARD_JUMP);
    her(tomb::ITEM_ROT_Y) = 0x1000;
    wait(5);
    CHECK(jumped() && her(tomb::ITEM_ROT_Y) == 0x1000 && her(tomb::ITEM_SPEED) == 0);
    wait(5);
    CHECK(jumped());
    // With the keyboard, tank controls: from the way she faces. An axis is positive both ways.
    axes[0] = 256;
    wait(5);
    CHECK(jumped(0x4) && her(tomb::ITEM_ROT_Y) == 0x1000 - 0x4000 && her(tomb::ITEM_SPEED) == 40);
    axes[0] = 0;
    // Modern Controls: from the camera. Straight back, out of a sideways jump.
    g_table[tomb::IFACE_FLAGS] = 2;
    mem<int16_t>(tomb::now->move_ref_yaw) = 0x2000;
    in_the_air(tomb::ST_LEFT_JUMP);
    her(tomb::ITEM_SPEED) = 60;
    wait(5);
    CHECK(jumped(0x2) && her(tomb::ITEM_ROT_Y) == static_cast<int16_t>(0xA000) && her(tomb::ITEM_SPEED) == 60);
    CHECK(posed(tomb::ANIM_FALL_FORWARD, tomb::ST_FORWARD_JUMP));
    axes[0] = axes[1] = 181;                         // the pad: right and forward
    wait(5);
    CHECK(jumped() && her(tomb::ITEM_ROT_Y) == 0x2000 + 0x2000);
    at<int32_t>(g_table, tomb::IFACE_SCHEME) = 3;     // the classic scheme after all
    her(tomb::ITEM_ROT_Y) = 0;
    wait(5);
    CHECK(jumped() && her(tomb::ITEM_ROT_Y) == 0x2000);
    memset(g_table, 0, sizeof g_table);
    axes[0] = axes[1] = 0;
    stand();
    tick();
}

static void switches() {
    only({});
    g_heard.clear();
    press("fly_key");
    CHECK(g_rows.at("fly").value == 1 && g_heard == "+");
    press("fly_key");
    CHECK(g_rows.at("fly").value == 0 && g_heard == "+-");
    for (const auto& [id, r] : g_rows)
        if (r.row.kind == TRML_KEY) CHECK(r.row.on_press && r.row.desc);
}

static void place(int n, int object, uint16_t flags = 0) {
    memset(item_at(n), 0, tomb::ITEM_STRIDE);
    at<int16_t>(item_at(n), tomb::ITEM_OBJECT) = static_cast<int16_t>(object);
    at<uint16_t>(item_at(n), tomb::ITEM_FLAGS) = flags;
}
static void in_room(int r, const std::vector<int>& items) {
    int16_t* link = &at<int16_t>(room_at(r), tomb::ROOM_ITEM_LIST);
    for (const int n : items) {
        *link = static_cast<int16_t>(n);
        link = &at<int16_t>(item_at(n), tomb::ITEM_NEXT_ITEM);
    }
    *link = -1;
}
static std::vector<int> found_in(int r) {
    std::vector<int> v;
    for (int n = at<int16_t>(room_at(r), tomb::ROOM_ITEM_LIST); n >= 0 && v.size() < 50; n = at<int16_t>(item_at(n), tomb::ITEM_NEXT_ITEM)) v.push_back(n);
    return v;
}
static bool gone(int n) { return (at<uint16_t>(item_at(n), tomb::ITEM_FLAGS) & 6) == 6; }
constexpr int16_t kWolf = 7;
static void level_items() {
    stand();
    place(1, O.shotgun);
    place(2, O.key1);
    place(3, kWolf);
    place(4, O.left);
    place(5, O.medi, tomb::ITEM_STATUS_MASK);    // taken already
    place(6, O.uzi_ammo);
    place(7, O.puzzle1);
    in_room(0, {0, 1, 2, 3, 4});
    in_room(1, {5, 6, 7});
}

// ---- without the game ----

static std::map<int, int> g_added;
static int g_displayed = 0, g_hits = 0, g_hit_points = 0, g_hit_damage = 0;
static int g_lava = 0, g_water_seen = -1;
static const uint16_t* g_triggers_seen = nullptr;
static uint16_t g_coll_flags = 0;

static void stub(uint32_t rva, void* fn) {
    uint8_t jump[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    memcpy(jump + 2, &fn, 8);
    memcpy(g_base + rva, jump, sizeof jump);
}

static void fake_game() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x600000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    stub(tomb::now->inv_add_item, reinterpret_cast<void*>(+[](int o) { ++g_added[o]; return o >= tomb::now->guns.first && o < tomb::now->guns.first + tomb::now->guns.count ? 0 : 1; }));
    stub(tomb::now->inv_request, reinterpret_cast<void*>(+[](int o) { return g_added.count(o) ? g_added[o] : 0; }));
    stub(tomb::now->display_pickup, reinterpret_cast<void*>(+[](int16_t, uint8_t*) { ++g_displayed; }));
    if (tomb::now->lava_burn) g_originals[tomb::now->lava_burn] = reinterpret_cast<void*>(+[](uintptr_t) { ++g_lava; });
    else g_originals[tomb::now->test_triggers] = reinterpret_cast<void*>(+[](const uint16_t* data, int) {
        g_triggers_seen = data;
        g_lava += data && (*data & tomb::FD_KIND) == tomb::FD_LAVA;
    });
    const auto burns = +[](int16_t) {
        g_water_seen = her_info(tomb::INFO_WATER_STATUS);
        her(tomb::ITEM_HITPOINTS) -= 100;
        her_flags() |= tomb::ITEM_HIT;
    };
    for (const uint32_t rva : {tomb::now->flame_control, tomb::now->lava_fx_control, tomb::now->fire_control})
        if (rva) g_originals[rva] = reinterpret_cast<void*>(burns);
    g_originals[tomb::now->hurt_lara] = reinterpret_cast<void*>(+[](int damage, int, uint32_t, int, void*) {
        her(tomb::ITEM_HITPOINTS) = damage < 0 ? int16_t(-1) : static_cast<int16_t>(her(tomb::ITEM_HITPOINTS) - damage);
        her_flags() |= tomb::ITEM_HIT;
        return damage;
    });
    g_originals[tomb::now->weapon_hit] = reinterpret_cast<void*>(+[](uint8_t* item, int16_t, int damage) {
        ++g_hits;
        g_hit_points = at<int16_t>(item, tomb::ITEM_HITPOINTS);
        g_hit_damage = damage;
    });
    if (tomb::now->flare_control)
        g_originals[tomb::now->flare_control] = reinterpret_cast<void*>(+[](int16_t n) { ++at<uint32_t>(item_at(n), tomb::ITEM_FLARE_AGE); });
    g_originals[tomb::now->inv_remove_item] = reinterpret_cast<void*>(+[](int o) { return g_added[o] > 0 ? g_added[o]--, 1 : 0; });
    stub(tomb::now->under_water, reinterpret_cast<void*>(fake_under_water));
    g_originals[tomb::now->above_water] = reinterpret_cast<void*>(+[](uint8_t*) { ++g_walks; });
    g_originals[tomb::now->bubbles] = reinterpret_cast<void*>(+[](uint8_t*) { ++g_bubbles_made; });
    g_originals[tomb::now->air_bar] = reinterpret_cast<void*>(+[](int) { ++g_bars; });
    if (tomb::now->swim_coll)
        g_originals[tomb::now->swim_coll] = reinterpret_cast<void*>(+[](uint8_t*, uint8_t*) { g_status_seen = her_info(tomb::INFO_WATER_STATUS); });
    g_originals[tomb::now->test_slide] = reinterpret_cast<void*>(+[](uint8_t*, uint8_t*) { return 1; });
    g_originals[tomb::now->coll_info] =
        reinterpret_cast<void*>(+[](uint8_t* c, int, int, int, int16_t, int) { g_coll_flags = at<uint16_t>(c, tomb::COLL_FLAGS); });
    game_memory();
}

// What she has left, and what the game is told, right after a hit: before anything else could mend it, or draw it.
static void hits(int (*hurt)(int, int, uint32_t, int, void*)) {
    for (const int16_t points : {1000, 10}) {
        stand();
        only({});
        her(tomb::ITEM_HITPOINTS) = points;
        tick();
        CHECK(hurt(2, 2, 0, 0, nullptr) == 2 && her(tomb::ITEM_HITPOINTS) == points - 2 && (her_flags() & tomb::ITEM_HIT));
        her(tomb::ITEM_HITPOINTS) = points;
        her_flags() = 0;
        only({"god"});
        tick();
        for (int i = 0; i < 20; ++i) {               // flames, many in every tick; and more than she has left
            for (const int damage : {2, 2, 2, 150}) {
                CHECK(hurt(damage, damage, 0, 0, nullptr) == 0);
                CHECK(her(tomb::ITEM_HITPOINTS) == points && !(her_flags() & tomb::ITEM_HIT));
            }
            tick();
        }
        CHECK(hurt(-1, -1, 0, 0, nullptr) < 0 && her(tomb::ITEM_HITPOINTS) == -1);          // a boulder
        her(tomb::ITEM_ANIM) = 139;
        tick();
        CHECK(her(tomb::ITEM_HITPOINTS) == points && posed(tomb::ANIM_STOP, tomb::ST_STOP));
        CHECK(hurt(10000, 10000, 0, 0, nullptr) == 10000 && her(tomb::ITEM_HITPOINTS) < 1);  // a T. rex
        tick();
        CHECK(her(tomb::ITEM_HITPOINTS) == points);
    }
    only({});
    tick();
    her(tomb::ITEM_HITPOINTS) = 0;                    // dead already
    tick();
    only({"god"});
    tick();
    hurt(5, 5, 0, 0, nullptr);
    CHECK(her(tomb::ITEM_HITPOINTS) == -5);
    stand();
    only({});
    tick();
}

static void lava_floor() {                            // with nothing else on it
    static const uint16_t data = tomb::FD_LAVA | tomb::FD_LAST;
    if (tomb::now->lava_burn) hook<void(uintptr_t)>(tomb::now->lava_burn)(0);
    else hook<void(const uint16_t*, int)>(tomb::now->test_triggers)(&data, 0);
}

static void fake_hooks() {
    const auto slide = hook<int(uint8_t*, uint8_t*)>(tomb::now->test_slide);
    const auto coll = hook<void(uint8_t*, int, int, int, int16_t, int)>(tomb::now->coll_info);
    uint8_t c[0x100] = {};
    auto look = [&] { at<uint16_t>(c, tomb::COLL_FLAGS) = 0xF; coll(c, 0, 0, 0, 0, 762); return g_coll_flags; };
    for (const bool on : {false, true, false}) {
        only({});
        if (on) only({"fireproof", "footing"});
        for (const uint32_t rva : {tomb::now->flame_control, tomb::now->lava_fx_control, tomb::now->fire_control}) {
            if (!rva) continue;
            stand();
            tick();
            hook<void(int16_t)>(rva)(0);
            CHECK(her(tomb::ITEM_HITPOINTS) == (on ? 1000 : 900) && her_flags() == (on ? 0 : tomb::ITEM_HIT));
            CHECK(g_water_seen == (on && rva != tomb::now->lava_fx_control ? 3 : 0) && her_info(tomb::INFO_WATER_STATUS) == 0);
            her(tomb::ITEM_HITPOINTS) = 0;            // dead: nobody brings her back
            hook<void(int16_t)>(rva)(0);
            CHECK(her(tomb::ITEM_HITPOINTS) == -100);
        }
        const int burnt = g_lava;
        lava_floor();
        CHECK(g_lava - burnt == (on ? 0 : 1));
        if (tomb::now->test_triggers) {              // what comes after the lava is still looked at; and another's step
            const auto step = hook<void(const uint16_t*, int)>(tomb::now->test_triggers);
            const uint16_t data[] = {tomb::FD_LAVA, 0x8004};
            CHECK(g_triggers_seen == nullptr || !on);
            step(data, 0);
            CHECK(g_triggers_seen == data + (on ? 1 : 0));
            step(data, 1);
            CHECK(g_triggers_seen == data);
            step(data + 1, 0);
            CHECK(g_triggers_seen == data + 1);
            step(nullptr, 0);
            CHECK(g_triggers_seen == nullptr);
        }
        stand();
        tick([&] { CHECK(slide(g_her, c) == (on ? 0 : 1) && look() == (on ? tomb::COLL_LAVA_IS_PIT : 0xF)); });
        CHECK(look() == 0xF);                        // not while something else is moved
    }
    if (tomb::now->test_triggers) {                  // flying, she touches no floor: nor a deadly one
        const auto step = hook<void(const uint16_t*, int)>(tomb::now->test_triggers);
        const uint16_t data[] = {tomb::FD_LAVA, 0x8004};
        for (const bool on : {true, false}) {
            only({});
            if (on) only({"fly"});
            stand();
            tick([&] {
                step(data, 0);
                CHECK(g_triggers_seen == data + (on ? 1 : 0));
                step(data, 1);
                CHECK(g_triggers_seen == data);
            });
        }
    }
    mem<uint8_t*>(tomb::now->lara_item) = nullptr; // between two levels
    only({"god", "air", "fireproof", "fly", "feather", "footing", "double_jump", "infinite_jump"});
    her_info(tomb::INFO_WATER_STATUS) = 0;
    const int16_t before = her(tomb::ITEM_HITPOINTS);
    tick();
    CHECK(her(tomb::ITEM_HITPOINTS) == before && room_flags(0) == 0);
    mem<uint8_t*>(tomb::now->lara_item) = g_her;
}

// What the enemy in item 9, one of these with so many hit points, has left when the function hooked is done.
static int hit(int object, int16_t points, int16_t tony = 0) {
    static uint8_t* const enemy = item_at(9);
    memset(enemy, 0, tomb::ITEM_STRIDE);
    at<int16_t>(enemy, tomb::ITEM_OBJECT) = static_cast<int16_t>(object);
    at<int16_t>(enemy, tomb::ITEM_HITPOINTS) = points;
    at<int16_t>(enemy, tomb::ITEM_TONY_PHASE) = tony;
    const int hits = g_hits;
    hook<void(uint8_t*, int16_t, int)>(tomb::now->weapon_hit)(enemy, 1, 3);
    CHECK(g_hits == hits + 1 && g_hit_points == points && g_hit_damage == 3);   // the game's own runs, and sees what is true
    return at<int16_t>(enemy, tomb::ITEM_HITPOINTS);
}

static void fake_weapons() {
    stand();
    only({});
    tick();
    CHECK(hit(7, 500) == 500);
    only({"one_hit"});
    tick();
    CHECK(hit(7, 500) == 1 && hit(7, 32000) == 1 && hit(7, 1) == 1 && hit(7, 0) == 0 && hit(7, -16384) == -16384);
    // Those with rules of their own; in another game the same number is somebody else.
    CHECK(hit(6, 1000) == (tomb::now->bit == TRML_GAME_TR1 ? 1000 : 1));
    CHECK(hit(57, 300) == (tomb::now->bit == TRML_GAME_TR3 ? 300 : 1));
    CHECK(hit(73, 100) == (tomb::now->bit == TRML_GAME_TR3 ? 100 : 1) && hit(73, 100, 2) == 1);
    hook<void(uint8_t*, int16_t, int)>(tomb::now->weapon_hit)(g_her, 1, 3);
    CHECK(her(tomb::ITEM_HITPOINTS) == 1000);
    only({});
    tick();
    CHECK(hit(7, 500) == 500);
}

// What `rounds` of a gun are after `ticks` in each of which `shots` are fired, or as many as there are.
static int32_t after(uint32_t gun, int32_t rounds, int shots, int ticks = 1) {
    int32_t& left = at<int32_t>(g_base + tomb::now->lara_info, gun);
    left = rounds;
    for (int i = 0; i < ticks; ++i)
        tick([&] {
            for (int s = 0; s < shots; ++s) {
                CHECK((left > 0) == (rounds > 0));    // she never finds a gun empty that is not
                if (left > 0) --left;
            }
            CHECK(rounds < 1 || left > 0);
        });
    return left;
}

static void ammo() {
    stand();
    only({});
    const uint32_t gun = tomb::now->rounds[0];
    int32_t& left = at<int32_t>(g_base + tomb::now->lara_info, gun);
    left = 50;
    tick([&] { left -= 2; });
    CHECK(left == 48);
    only({"ammo"});
    int guns = 0;
    for (const uint32_t g : tomb::now->rounds) {
        if (!g) continue;
        ++guns;
        for (const int32_t rounds : {1, 2, 3, 4, 5, 6, 50, 5000}) CHECK(after(g, rounds, 0) == rounds && after(g, rounds, 6, 9) == rounds);
        CHECK(after(g, 0, 2) == 0);                  // empty stays empty
    }
    CHECK(guns == tomb::now->guns.count - 1);        // all but the pistols
    left = 50;
    tick([&] { left += 40; });                       // picked up
    CHECK(left == 90);
    left = 0;
    tick([&] { left += 40; });
    CHECK(left == 40);
    tick([&] { left -= 2; mem<uint8_t*>(tomb::now->lara_item) = nullptr; });   // she is gone: what was lent is not left there
    CHECK(left == 40);
    mem<uint8_t*>(tomb::now->lara_item) = g_her;
    tick([&] { left -= 2; g_rows.at("ammo").value = 0; });   // off in the middle of it
    CHECK(left == 40);
    tick([&] { CHECK(left == 40); left -= 2; });
    CHECK(left == 38);
    if (tomb::now->harpoons) {                       // she reloads after a shot that leaves a multiple of 4: every fourth
        only({"ammo"});
        int32_t& harpoons = at<int32_t>(g_base + tomb::now->lara_info, tomb::now->harpoons);
        for (const int32_t rounds : {1, 2, 3, 4, 41}) {
            harpoons = rounds;
            std::vector<int> reloads;
            for (int shot = 0; shot < 12; ++shot) {
                tick([&] { if (--harpoons % 4 == 0) reloads.push_back(shot); });
                tick();                              // (not every tick has a shot)
                CHECK(harpoons == rounds);
            }
            CHECK(reloads.size() == 3 && reloads[1] - reloads[0] == 4 && reloads[2] - reloads[1] == 4);
        }
    } else CHECK(tomb::now->bit == TRML_GAME_TR1);
    only({});
    for (const uint32_t g : tomb::now->rounds) if (g) at<int32_t>(g_base + tomb::now->lara_info, g) = 0;
    tick();
}

static void fake_giving() {
    only({});
    level_items();
    g_added = {{O.pistols, 1}};
    press("weapons");
    CHECK(g_added.size() == 1 && !g_rows.at("given").text.empty());   // not before the next tick
    tick();
    std::map<int, int> want;
    for (int g = 0; g < tomb::now->guns.count; ++g) want[tomb::now->guns.first + g] = 1;
    for (const tomb::Boxes& b : tomb::now->ammo)
        if (b.count) want[b.object] = b.count;
    CHECK(g_added == want && !gone(1) && want.count(O.uzi_ammo));
    CHECK(g_rows.at("given").text == "New guns: " + std::to_string(tomb::now->guns.count - 1) + ", plus ammo");
    g_added = {};
    press("items_key");
    tick();
    want = {{O.medi, 10}, {O.big_medi, 10}, {O.shotgun, 1}, {O.key1, 1}, {O.uzi_ammo, 1}, {O.puzzle1, 1}};
    if (tomb::now->supplies[2].count) want[tomb::now->supplies[2].object] = 5;   // flares
    CHECK(g_added == want);
    CHECK(gone(1) && gone(2) && !gone(3) && !gone(4) && gone(6) && gone(7));
    CHECK((found_in(0) == std::vector<int>{0, 3, 4}) && (found_in(1) == std::vector<int>{5}));
    CHECK(mem<uint8_t>(tomb::now->pickup_stat) == 4 && g_displayed == 4 && g_rows.at("given").text == "Medipacks: 20, found: 4");
    g_added = {};
    tick();
    CHECK(g_added.empty());                          // once
    her(tomb::ITEM_HITPOINTS) = 0;
    press("weapons");
    tick();
    her(tomb::ITEM_HITPOINTS) = 1000;
    tick();
    CHECK(g_added.empty() && g_rows.at("given").text == "Not while she is dead");
}

static uint32_t& flare_age(int n) { return at<uint32_t>(item_at(n), tomb::ITEM_FLARE_AGE); }

static void fake_flares() {
    if (tomb::now->bit == TRML_GAME_TR1) return CHECK(!tomb::now->flare_control && !g_rows.count("flare") && !g_rows.count("flare_key"));
    stand();
    int16_t& hand = her_info(tomb::INFO_FLARE_AGE);
    const auto burn = [&](int ticks, int lying) {    // the last one thrown has the highest number, and comes first
        for (int i = 0; i < ticks; ++i) {
            tick([&] { ++hand; });
            for (int n = lying; n > 0; --n) hook<void(int16_t)>(tomb::now->flare_control)(static_cast<int16_t>(n));
        }
    };
    const auto lit = [&](uint16_t age) { for (int n = 1; n <= 12; ++n) flare_age(n) = age | (n % 2 ? 0x8000 : 0); hand = static_cast<int16_t>(age); };
    only({});
    lit(500);
    burn(100, 12);
    CHECK(hand == 600 && flare_age(1) == (600 | 0x8000) && flare_age(12) == 600);
    only({"flare"});
    lit(0);                                          // it flares up as always
    burn(30, 12);
    CHECK(hand == 30 && flare_age(2) == 30 && flare_age(12) == 30);
    lit(500);
    burn(300, 8);
    CHECK(hand == 61);
    for (int n = 1; n <= 8; ++n) CHECK(flare_age(n) == (61u | (n % 2 ? 0x8000 : 0)));
    lit(500);
    burn(300, 12);                                   // too many: the first ones thrown burn down
    for (int n = 1; n <= 12; ++n) CHECK((flare_age(n) & 0x7FFF) == (n > 4 ? 61u : 800u));
    only({});
    burn(10, 12);
    CHECK(hand == 71 && flare_age(12) == 71);
    for (int n = 1; n <= 12; ++n) flare_age(n) = 0;
    hand = 0;
}

static void fake_supplies() {
    static const auto take = [](int o) { return hook<int(int)>(tomb::now->inv_remove_item)(o); };
    const auto& s = tomb::now->supplies;
    stand();
    for (const bool on : {false, true}) {
        only({});
        if (on) only({"supplies"});
        tick();
        g_added = {{O.key1, 2}, {O.uzi_ammo, 2}};
        for (int i = 0; i < 3; ++i) {
            if (!s[i].count) continue;
            g_added[s[i].object] = 2;
            CHECK(take(s[i].object) == 1 && g_added[s[i].object] == (on ? 2 : 1));
            g_added[s[i].object] = 0;
            CHECK(take(s[i].object) == 0 && g_added[s[i].object] == 0);          // she has none: none stays none
        }
        CHECK(take(O.key1) == 1 && g_added[O.key1] == 1 && take(O.uzi_ammo) == 1 && g_added[O.uzi_ammo] == 1);
    }
    only({});
    tick();
    g_added = {};
}

static void refused_hooks() {                        // the mod once more, with another mod in the way
    g_hooks.clear();
    g_refused = tomb::now->flame_control;
    CHECK(trml_mod_init(&kHost, nullptr) == 1);
    CHECK(!g_rows.at("fireproof").enabled && g_rows.at("footing").enabled && g_rows.at("god").enabled);
    only({});
    press("fireproof_key");
    CHECK(g_rows.at("fireproof").value == 0);
    only({"fireproof"});
    stand();
    tick();
    const int burnt = g_lava;
    lava_floor();
    CHECK(g_lava == burnt + 1);                      // the one hook that did go in: as without it
}

// ---- the game's own code ----

static int crash_place(const EXCEPTION_POINTERS* e) {
    const auto rip = reinterpret_cast<uint8_t*>(e->ContextRecord->Rip);
    printf("crash at %s+0x%llX, address %llX\n", rip >= g_base && rip < g_base + 0x600000 ? "the game" : "?",
           static_cast<unsigned long long>(rip - g_base), static_cast<unsigned long long>(e->ExceptionRecord->ExceptionInformation[1]));
    return EXCEPTION_EXECUTE_HANDLER;
}
static bool guarded(const char* what, void (*f)()) {
    __try {
        f();
        return true;
    } __except (crash_place(GetExceptionInformation())) {
        printf("%s: crashed\n", what);
    }
    CHECK(!"no crash");
    return false;
}

// One shot at the enemy in item 9, by the game's own code: what it has left. In TR2 and 3 that is HitTarget; in TR1 it is part
// of FireWeapon, which gets one big sphere right ahead as all there is of the enemy.
static int shoot(int16_t points, int16_t tony = 0, int object = 7) {
    uint8_t* const enemy = item_at(9);
    memset(enemy, 0, tomb::ITEM_STRIDE);
    at<int16_t>(enemy, tomb::ITEM_OBJECT) = static_cast<int16_t>(object);
    at<int16_t>(enemy, tomb::ITEM_HITPOINTS) = points;
    at<int16_t>(enemy, tomb::ITEM_TONY_PHASE) = tony;
    if (tomb::now->bit == TRML_GAME_TR1) {
        static int16_t angles[2] = {};
        CHECK(reinterpret_cast<int (*)(int, uint8_t*, uint8_t*, int16_t*)>(g_base + where(0x29440, 0x292B0, 0x29440))(1, enemy, g_her, angles) == 1);
    } else {
        reinterpret_cast<void (*)(uint8_t*, int*, int)>(g_base + (tomb::now->bit == TRML_GAME_TR2 ? where(0x4CF10, 0x4CE80, 0x4D270) : where(0x6B920, 0x6B3F0, 0x6B430)))(enemy, nullptr, 2);
    }
    CHECK(at<uint16_t>(enemy, tomb::ITEM_FLAGS) & tomb::ITEM_HIT);
    return at<int16_t>(enemy, tomb::ITEM_HITPOINTS);
}

// The Gold Edition's code asks the exe it is in for the time: at a fixed place of tomb123.exe, where that keeps the address of
// timeGetTime. Here the exe is this program: it is told of a block of ours, with a clock of ours at that place.
static void gold_exe() {
    static uint8_t* const exe = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x70000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    at<void*>(exe, 0x66650) = reinterpret_cast<void*>(+[]() -> DWORD { return GetTickCount(); });
    // (where the game's DLL keeps the address of GetModuleHandleW)
    void*& asked = mem<void*>(tomb::now->bit == TRML_GAME_TR1 ? 0xBF078 : tomb::now->bit == TRML_GAME_TR2 ? 0xF1078 : 0x141078);
    CHECK(asked == reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetModuleHandleW")));
    DWORD old;
    VirtualProtect(&asked, sizeof asked, PAGE_READWRITE, &old);
    asked = reinterpret_cast<void*>(+[](const wchar_t* name) -> HMODULE { return name ? GetModuleHandleW(name) : reinterpret_cast<HMODULE>(exe); });
    VirtualProtect(&asked, sizeof asked, old, &old);
}

static void real_code() {
    static const auto slide = reinterpret_cast<int (*)(uint8_t*, uint8_t*)>(g_base + tomb::now->test_slide);
    static const auto lava = +[] {                   // on a lava floor
        static const uint16_t data = tomb::FD_LAVA | tomb::FD_LAST;
        if (tomb::now->lava_burn) reinterpret_cast<void (*)(uint8_t*)>(g_base + tomb::now->lava_burn)(g_her);
        else reinterpret_cast<void (*)(const uint16_t*, int)>(g_base + tomb::now->test_triggers)(&data, 0);
    };
    static const auto coll = reinterpret_cast<void (*)(uint8_t*, int, int, int, int16_t, int)>(g_base + tomb::now->coll_info);
    static uint8_t c[0x200];
    guarded("TestLaraSlide", [] {
        only({});
        stand();
        tick();
        memset(c, 0, sizeof c);
        CHECK(slide(g_her, c) == 0 && her(tomb::ITEM_STATE) == tomb::ST_STOP);
        c[tomb::COLL_TILT_X] = 4;
        CHECK(slide(g_her, c) == 1 && (her(tomb::ITEM_STATE) == tomb::ST_SLIDE || her(tomb::ITEM_STATE) == tomb::ST_SLIDE_BACK));
        only({"footing"});
        tick();                                      // the slide under way stops
        CHECK(posed(tomb::ANIM_STOP, tomb::ST_STOP) && slide(g_her, c) == 0 && her(tomb::ITEM_STATE) == tomb::ST_STOP);
    });
    guarded("GetCollisionInfo", [] {
        for (const bool on : {false, true}) {        // on flat ground the answer is the same, with and without
            only({});
            if (on) only({"footing"});
            stand();
            static uint8_t seen[2][sizeof c];
            tick([&] {
                memset(c, 0, sizeof c);
                at<int32_t>(c, 0x68) = 100;          // (its radius)
                at<uint16_t>(c, tomb::COLL_FLAGS) = 0;
                coll(c, 1536, 0, 1536, 0, 762);
            });
            memcpy(seen[on], c, sizeof c);
            if (on) CHECK(!memcmp(seen[0], seen[1], sizeof c));
            bool any = false;
            for (const uint8_t b : seen[on]) any |= b != 0;
            CHECK(any);
        }
    });
    guarded("a hit", [] { hits(reinterpret_cast<int (*)(int, int, uint32_t, int, void*)>(g_base + tomb::now->hurt_lara)); });
    guarded("a lava floor", [] {
        mem<int16_t>(P.free_effect) = -1;   // (no room for new flames)
        only({"fireproof"});
        stand();
        tick();
        lava();
        CHECK(her(tomb::ITEM_HITPOINTS) == 1000);
        only({});
        tick();
        lava();
        CHECK(her(tomb::ITEM_HITPOINTS) == -1);
        only({"god"});
        stand();
        tick([] { lava(); });
        CHECK(her(tomb::ITEM_HITPOINTS) == 1000);
    });
    for (uint32_t i = 0; i < 0x340; i += 8)          // (the exe's callbacks: none does anything here)
        at<void*>(g_table, i) = reinterpret_cast<void*>(+[]() -> int64_t { return 0; });
    // The sounds, and the picture of what is picked up, need the game's sound and renderer: left out.
    for (const uint32_t rva : {P.sound1, P.sound2, tomb::now->display_pickup}) {
        DWORD old;
        VirtualProtect(g_base + rva, 1, PAGE_EXECUTE_READWRITE, &old);
        g_base[rva] = 0xC3;
    }
    guarded("a shot", [] {
        const uint32_t kills = tomb::now->bit == TRML_GAME_TR1 ? where(0x4F4BDC, 0x4F3C9C, 0x4F4BDC) : tomb::now->bit == TRML_GAME_TR2 ? where(0x532D38, 0x531DF8, 0x530FB8) : where(0x594E34, 0x591EF4, 0x593094);
        if (tomb::now->bit == TRML_GAME_TR1) {
            DWORD old;
            const uint32_t spheres = where(0x43E60, 0x43FA0, 0x43E60), blood = where(0x13D80, 0x13D60, 0x13D80);
            VirtualProtect(g_base + spheres, 12, PAGE_EXECUTE_READWRITE, &old);      // GetSpheres
            stub(spheres, reinterpret_cast<void*>(+[](uint8_t*, int32_t (*out)[4], int) {
                out[0][0] = out[0][1] = 0, out[0][2] = 1200, out[0][3] = 1000;
                return 1;
            }));
            VirtualProtect(g_base + blood, 1, PAGE_EXECUTE_READWRITE, &old);         // DoBloodSplat
            g_base[blood] = 0xC3;
            mem<uint8_t*>(where(0x110928, 0x10F928, 0x110928)) = g_base + where(0x2CB0C0, 0x2CA180, 0x2CB0C0);   // the matrix stack
        }
        stand();
        only({});
        tick();
        const int before = mem<int32_t>(kills), left = shoot(500);
        CHECK(left < 500 && left > 450 && mem<int32_t>(kills) == before);
        only({"one_hit"});
        tick();
        const int dead = shoot(500);
        CHECK(dead <= 0 && dead > -50 && mem<int32_t>(kills) == before + 1);           // a kill like any other
        CHECK(shoot(32000) <= 0 && mem<int32_t>(kills) == before + 2);
        printf("    a shot at 500 hit points: %d left, with the cheat %d\n", left, dead);
        if (tomb::now->bit == TRML_GAME_TR3) CHECK(shoot(100, 0, tomb::TR3_TONY) == 98 && shoot(100, 2, tomb::TR3_TONY) <= 0);
        if (tomb::now->bit == TRML_GAME_TR1) CHECK(shoot(1000, 0, tomb::TR1_DOUBLE) > 950);
        only({});
        tick();
    });
    guarded("FireWeapon", [] {                       // the guns that fire bullets, at nothing, with one round left
        static const auto fire = reinterpret_cast<int (*)(int, uint8_t*, uint8_t*, int16_t*)>(
            g_base + (tomb::now->bit == TRML_GAME_TR1 ? where(0x29440, 0x292B0, 0x29440) : tomb::now->bit == TRML_GAME_TR2 ? where(0x4CAC0, 0x4CA40, 0x4CE20) : where(0x6B3E0, 0x6AEB0, 0x6AEF0)));
        const uint32_t spheres = tomb::now->bit == TRML_GAME_TR1 ? where(0x43E60, 0x43FA0, 0x43E60) : tomb::now->bit == TRML_GAME_TR2 ? where(0x789D0, 0x78EF0, 0x78C10) : where(0xB4CD0, 0xB3350, 0xB45B0);
        DWORD old;
        VirtualProtect(g_base + spheres, 12, PAGE_EXECUTE_READWRITE, &old);           // GetSpheres: nothing there to be hit
        stub(spheres, reinterpret_cast<void*>(+[](uint8_t*, int32_t (*)[4], int) { return 0; }));
        static int16_t angles[2] = {};
        const uint32_t of[] = {tomb::now->rounds[0], tomb::now->rounds[1], tomb::now->rounds[2], tomb::now->harpoons ? 0x178u : 0u};
        for (int g = 0; g < 4; ++g) {
            if (!of[g]) continue;
            int32_t& left = at<int32_t>(g_base + tomb::now->lara_info, of[g]);
            for (const bool on : {false, true}) {
                stand();
                only({});
                if (on) only({"ammo"});
                left = 1;
                int fired = 0;
                tick([&] { for (int i = 0; i < 2; ++i) fired += fire(g + 2, item_at(9), g_her, angles) != 0; });
                printf("    gun %d, infinite ammo %d: %d of 2 shots with 1 round, %d left\n", g + 2, on, fired, left);
                CHECK(fired == (on ? 2 : 1) && left == (on ? 1 : 0));
            }
            left = 0;
        }
        only({});
        tick();
    });
    if (tomb::now->flare_control) guarded("flares", [] {   // in her hand and on the ground, for longer than they last
        const bool tr2 = tomb::now->bit == TRML_GAME_TR2;
        static const auto hand = reinterpret_cast<void (*)(int)>(g_base + (tr2 ? where(0x4D380, 0x4D2F0, 0x4D6E0) : where(0x6C9D0, 0x6C4A0, 0x6C500)));
        static const auto ground = reinterpret_cast<void (*)(int16_t)>(g_base + tomb::now->flare_control);
        const uint32_t joint = tr2 ? where(0x86680, 0x86B40, 0x86990) : where(0xD04B0, 0xCE8C0, 0xCF810);   // where her hand is: she has no skeleton here
        const uint32_t active = tr2 ? where(0x42D3A6, 0x42C466, 0x42B626) : where(0x48FEC0, 0x48CF80, 0x48E120);   // the first of the active items
        DWORD old;
        VirtualProtect(g_base + joint, 1, PAGE_EXECUTE_READWRITE, &old);
        g_base[joint] = 0xC3;
        mem<int16_t>(P.free_effect) = -1;
        for (const bool on : {false, true}) {
            stand();
            only({});
            if (on) only({"flare"});
            uint8_t* const lying = item_at(9);
            memset(lying, 0, tomb::ITEM_STRIDE);
            at<int16_t>(lying, tomb::ITEM_NEXT_ITEM) = -1;
            at<int32_t>(lying, tomb::ITEM_POS_X) = at<int32_t>(lying, tomb::ITEM_POS_Z) = 1536;
            at<int16_t>(room_at(0), tomb::ROOM_ITEM_LIST) = 9;
            at<int16_t>(lying, 0x20) = -1;           // the only one in the list of active items
            mem<int16_t>(active) = 9;
            int16_t& held = her_info(tomb::INFO_FLARE_AGE);
            held = 1;
            int thrown = 0;                          // (thrown away when it is burnt out: her hands are then busy with it)
            for (int i = 0; i < 2500 && !thrown; ++i) {
                tick([&] { hand(held); });
                if (her_info(tomb::INFO_GUN_STATUS) == 3) thrown = i;
            }
            int out = 0;
            for (int i = 0; i < 2500 && !out; ++i) {
                tick();
                ground(9);
                if (at<int16_t>(room_at(0), tomb::ROOM_ITEM_LIST) != 9) out = i;     // the game took it away
            }
            printf("    a flare, everlasting %d: in her hand burnt out after %d ticks, on the ground after %d\n", on, thrown, out);
            CHECK(on ? !thrown && !out : thrown >= 899 && out >= 899);
            her_info(tomb::INFO_GUN_STATUS) = held = 0;
            at<int16_t>(room_at(0), tomb::ROOM_ITEM_LIST) = -1;
            mem<int16_t>(active) = -1;
            memset(lying, 0, tomb::ITEM_STRIDE);
        }
        only({});
        tick();
    });
    if (tomb::now->info_sprint) guarded("sprinting", [] {  // what the game does in every tick of it
        static const auto dash = reinterpret_cast<void (*)(uint8_t*, uint8_t*)>(g_base + where(0x5B060, 0x5AC30, 0x5ACD0));
        static uint8_t coll_of_hers[0x200];
        for (const bool on : {false, true}) {
            stand();
            only({});
            if (on) only({"sprint"});
            int16_t& left = her_info(tomb::now->info_sprint);
            left = 120;
            int stopped = 0;
            for (int i = 0; i < 500 && !stopped; ++i) {
                her(tomb::ITEM_STATE) = her(tomb::ITEM_STATE + 2) = 73;
                mem<uint32_t>(tomb::now->input_flags) = 0x40000000 | tomb::IN_FORWARD;
                tick([] { dash(g_her, coll_of_hers); });
                if (her(tomb::ITEM_STATE + 2) != 73) stopped = i;
            }
            printf("    sprinting, infinite %d: stopped after %d ticks, %d left\n", on, stopped, left);
            CHECK(on ? !stopped && left == 120 : stopped == 120 && left == 0);
        }
        stand();
        only({});
        tick();
    });
    guarded("LaraControl", [] {                      // the game's own state machine, in a dry room
        static const auto control = reinterpret_cast<void (*)(uintptr_t)>(g_base + tomb::now->lara_control);
        stand();
        for (const bool on : {false, true, false}) {
            only({});
            if (on) only({"fly"});
            for (int i = 0; i < 3; ++i) tick([] { control(0); });
            CHECK(her_info(tomb::INFO_WATER_STATUS) == (on ? 1 : 0) && room_flags(0) == 0);   // she swims, the room stays dry
        }
        if (tomb::now->bit != TRML_GAME_TR3) return;
        constexpr uint16_t kSwamp = 0x80;
        for (const bool on : {false, true}) {        // the same in a swamp, where the game lets nobody swim
            only({});
            if (on) only({"fly"});
            stand();
            room_flags(0) = kSwamp | 1;
            for (int i = 0; i < 3; ++i) tick([] { control(0); });
            printf("    in a swamp, flying %d: water status %d\n", on, her_info(tomb::INFO_WATER_STATUS));
            CHECK((her_info(tomb::INFO_WATER_STATUS) == 1) == on && room_flags(0) == (kSwamp | 1));
        }
        room_flags(0) = 0;
    });
    // The Gold Edition's function that the loader calls in LaraControl's place: it calls LaraControl, then gives her bubbles when she
    // was not under water before that and is after it, unless an animation made some meanwhile. It counts them where the function
    // for them begins, which goes on to the game's own (left out here: she has no skeleton).
    if (g_build == TRML_BUILD_GOLD) guarded("LaraControl, as the Gold Edition calls it", [] {
        const bool tr1 = tomb::now->bit == TRML_GAME_TR1, tr2 = tomb::now->bit == TRML_GAME_TR2;
        static const auto control = reinterpret_cast<void (*)(uintptr_t)>(g_base + (tr1 ? 0x1110A000 : tr2 ? 0x12589E00 : 0x71B200));
        static const int32_t* const made = &mem<int32_t>(tr1 ? 0x1110A22C : tr2 ? 0x1258A02C : 0x71B42C);
        DWORD old;
        VirtualProtect(g_base + tomb::now->bubbles + 5, 1, PAGE_EXECUTE_READWRITE, &old);
        g_base[tomb::now->bubbles + 5] = 0xC3;
        mem<int16_t>(P.free_effect) = -1;
        only({});                                    // without the cheat, into water: once, not again while she is under
        in_the_air(tomb::ST_FORWARD_JUMP, 90);
        at<int32_t>(g_her, tomb::ITEM_POS_Y) = -2048;
        room_flags(0) = 1;
        tick([] { control(0); });
        printf("    into water: water status %d, bubbles %d times\n", her_info(tomb::INFO_WATER_STATUS), *made);
        CHECK(her_info(tomb::INFO_WATER_STATUS) == 1 && *made == 1);
        tick([] { control(0); });
        CHECK(her_info(tomb::INFO_WATER_STATUS) == 1 && *made == 0);
        only({"fly"});                               // flying: never, in a dry room or in water
        for (const uint16_t wet : {0, 1}) {
            stand();
            room_flags(0) = wet;
            int most = 0;
            for (int i = 0; i < 5; ++i) {
                tick([] { control(0); });
                most = std::max<int>(most, *made);
            }
            printf("    flying, water %d: water status %d, bubbles %d times\n", wet, her_info(tomb::INFO_WATER_STATUS), most);
            CHECK(her_info(tomb::INFO_WATER_STATUS) == 1 && most == 0 && room_flags(0) == wet);
        }
        room_flags(0) = 0;
        only({});
        stand();
        tick();
    });
    guarded("no water for anybody else", [] {         // what the camera of TR2 and 3 takes for the surface is as without the cheat
        static const auto control = reinterpret_cast<void (*)(uintptr_t)>(g_base + tomb::now->lara_control);
        int32_t depth[2] = {};
        for (const bool on : {false, true}) {
            only({});
            if (on) only({"fly"});
            stand();
            at<int32_t>(g_her, tomb::ITEM_POS_Y) = -3000;
            her_flags() |= tomb::ITEM_AIRBORNE;
            tick([] { CHECK(room_flags(0) == 0); control(0); CHECK(room_flags(0) == 0); });
            if (tomb::now->bit != TRML_GAME_TR1) depth[on] = at<int32_t>(g_base + tomb::now->lara_info, 0x44);
        }
        printf("    distance to the surface: %d, flying %d\n", depth[0], depth[1]);
        CHECK(depth[0] == depth[1]);
        only({});
        stand();
        tick();
    });
    guarded("flying high above a deadly floor", [] {  // TR2 and 3 take a swimmer for somebody in it
        static const auto control = reinterpret_cast<void (*)(uintptr_t)>(g_base + tomb::now->lara_control);
        g_floor_data[5] = tomb::FD_LAVA | tomb::FD_LAST;
        for (int k = 0; k < 16; ++k) at<uint16_t>(g_sectors[0].data(), k * tomb::SECTOR_STRIDE) = 5;
        mem<int16_t>(P.free_effect) = -1;
        for (int i = 0; i < kAnims; ++i) at<int16_t>(g_anims.data(), i * tomb::ANIM_STRIDE + tomb::ANIM_FIRST_FRAME + 2) = 32000;   // (its last frame)
        for (const bool god : {false, true}) {       // (that would keep her alive, but stop her there)
            only({"fly"});
            if (god) only({"fly", "god"});
            stand();
            at<int32_t>(g_her, tomb::ITEM_POS_Y) = -2048;
            for (int i = 0; i < 12; ++i) {
                mem<uint32_t>(tomb::now->input_flags) = tomb::IN_JUMP;
                tick([] { control(0); });
            }
            printf("    god %d: %d hit points left, at speed %d\n", god, her(tomb::ITEM_HITPOINTS), her(tomb::ITEM_FALL_SPEED));
            CHECK(her(tomb::ITEM_HITPOINTS) == 1000 && her(tomb::ITEM_FALL_SPEED) > 150);
        }
        only({});
        stand();
        tick();
        game_memory();
    });
    guarded("flying into the next room", [] {        // room 1 begins where room 0 ends, at x = 3072
        static const auto control = reinterpret_cast<void (*)(uintptr_t)>(g_base + tomb::now->lara_control);
        at<int32_t>(room_at(1), 0x28) = 2048;
        for (int z = 1; z < 3; ++z) {
            at<uint16_t>(g_sectors[0].data(), (3 * 4 + z) * tomb::SECTOR_STRIDE) = 1;
            at<uint16_t>(g_sectors[1].data(), z * tomb::SECTOR_STRIDE) = 3;
        }
        for (int i = 0; i < kAnims; ++i) at<int16_t>(g_anims.data(), i * tomb::ANIM_STRIDE + tomb::ANIM_FIRST_FRAME + 2) = 32000;   // (its last frame)
        only({"fly"});
        stand();
        at<int32_t>(g_her, tomb::ITEM_POS_Y) = -2048;
        her(tomb::ITEM_ROT_Y) = 0x4000;
        her(tomb::ITEM_STATE) = her(tomb::ITEM_STATE + 2) = 17;   // swimming
        her(tomb::ITEM_ANIM) = 86;
        her(tomb::ITEM_FRAME) = 1086;
        her(tomb::ITEM_FALL_SPEED) = 200;
        her_info(tomb::INFO_WATER_STATUS) = 1;
        mem<uint32_t>(tomb::now->input_flags) = tomb::IN_JUMP;
        for (int i = 0; i < 40; ++i) tick([] { control(0); });
        printf("    40 ticks: from x 1536 in room 0 to x %d in room %d\n", at<int32_t>(g_her, tomb::ITEM_POS_X), her(tomb::ITEM_ROOM));
        CHECK(her(tomb::ITEM_ROOM) == 1 && at<int32_t>(g_her, tomb::ITEM_POS_X) > 3300 && her_info(tomb::INFO_WATER_STATUS) == 1);
        CHECK(room_flags(0) == 0 && room_flags(1) == 0);
        only({});
        tick([] { control(0); });
        CHECK(her_info(tomb::INFO_WATER_STATUS) == 0);
        game_memory();
        at<int32_t>(room_at(1), 0x28) = 0;
    });
    // With her swimming animations as they are in every level: their sounds and bubbles are commands at some of their frames
    // (here all of them sounds, to be counted), and what she does next depends on theirs.
    guarded("flying, on the game's own animations", [] {
        static const auto control = reinterpret_cast<void (*)(uintptr_t)>(g_base + tomb::now->lara_control);
        const bool tr1 = tomb::now->bit == TRML_GAME_TR1, tr2 = tomb::now->bit == TRML_GAME_TR2;
        static int16_t commands[] = {5, 1086 + 16, 35, 5, 1086 + 33, 35, 5, 1109, 35, 5, 1108 + 7, 3, 5, 1108 + 18, 3, 5, 1108 + 29, 3};
        // (The Gold Edition's TR1 has functions of its own before the one that plays a sound: sound 3 they drop when it is hers.)
        if (tr1 && g_build == TRML_BUILD_GOLD) commands[11] = commands[14] = commands[17] = 35;
        static int16_t changes[][3] = {{18, 1, 0}, {13, 1, 1}, {17, 1, 2}, {17, 1, 3}, {39, 1, 4}};      // to a state: ranges, the first
        static int16_t ranges[][4] = {{1086, 1122, 87, 1087}, {1087, 1088, 107, 1107}, {1087, 1088, 86, 1086}, {1108, 1172, 109, 1109}, {1108, 1172, 130, 1130}};
        mem<void*>(tr1 ? where(0x420398, 0x41F458, 0x420398) : tr2 ? where(0x434468, 0x433528, 0x4326E8) : where(0x4954C8, 0x492588, 0x493728)) = commands;
        mem<void*>(tr1 ? where(0x420388, 0x41F448, 0x420388) : tr2 ? where(0x434458, 0x433518, 0x4326D8) : where(0x4954B8, 0x492578, 0x493718)) = changes;
        mem<void*>(tr1 ? where(0x4203A8, 0x41F468, 0x4203A8) : tr2 ? where(0x4344A8, 0x433568, 0x432728) : where(0x4955A8, 0x492668, 0x493808)) = ranges;
        const auto anim = [](int n, int16_t state, int frames, int16_t next, std::array<int16_t, 4> what) {
            uint8_t* a = g_anims.data() + n * tomb::ANIM_STRIDE;
            at<int16_t>(a, 0x0A) = state;
            at<int16_t>(a, 0x16) = static_cast<int16_t>(1000 + n + frames - 1);
            at<int16_t>(a, 0x18) = next;
            at<int16_t>(a, 0x1A) = static_cast<int16_t>(1000 + next);
            memcpy(a + 0x1C, what.data(), 8);        // (changes: how many, the first; commands: how many, the first)
        };
        anim(86, 17, 37, 86, {1, 0, 2, 0});
        anim(87, 18, 1, 87, {2, 1, 0, 0});
        anim(107, 13, 11, 108, {0, 0, 0, 0});
        anim(108, 13, 65, 108, {2, 3, 3, 9});
        anim(109, 17, 7, 86, {0, 0, 1, 6});
        anim(130, 39, 60, 108, {0, 0, 0, 0});
        static int sounds = 0;
        stub(P.sound1, reinterpret_cast<void*>(+[](int, void*, uint32_t) { ++sounds; }));
        const auto hold = [](uint32_t keys, int ticks) {
            int fastest = 0;
            for (int i = 0; i < ticks; ++i) {
                mem<uint32_t>(tomb::now->input_flags) = keys;
                const int32_t x = at<int32_t>(g_her, tomb::ITEM_POS_X), z = at<int32_t>(g_her, tomb::ITEM_POS_Z);
                tick([] { control(0); });
                fastest = std::max(fastest, abs(at<int32_t>(g_her, tomb::ITEM_POS_X) - x) + abs(at<int32_t>(g_her, tomb::ITEM_POS_Z) - z));
            }
            return fastest;
        };
        for (const bool on : {false, true}) {        // in water without it; in the air with it
            only({});
            if (on) only({"fly"});
            stand();
            at<int32_t>(g_her, tomb::ITEM_POS_Y) = -2048;
            if (!on) {
                room_flags(0) = 1;
                her_info(tomb::INFO_WATER_STATUS) = 1;
                pose(g_her, tomb::ANIM_TREAD, tomb::ST_TREAD);
            }
            sounds = 0;
            hold(0, 70);
            const int32_t rest = at<int32_t>(g_her, tomb::ITEM_POS_Y);
            const int floating = sounds;
            if (on) hold(tomb::IN_JUMP | tomb::IN_ACTION, 5);
            hold(tomb::IN_JUMP, 70);
            printf("    flying %d: %d sounds and bubbles afloat, %d more on the way; anim %d\n", on, floating, sounds - floating, her(tomb::ITEM_ANIM));
            CHECK(on ? sounds == 0 && her(tomb::ITEM_ANIM) == tomb::ANIM_GLIDE && rest == -2048 - 384 : floating > 0 && sounds > floating);
            room_flags(0) = 0;
        }
        for (int way = 0; way < 24; ++way) {         // full speed at the walls, the floor and the ceiling of a closed room
            stand();
            at<int32_t>(g_her, tomb::ITEM_POS_X) = at<int32_t>(g_her, tomb::ITEM_POS_Z) = 2048;
            at<int32_t>(g_her, tomb::ITEM_POS_Y) = -1500;
            tick([] { control(0); });
            her(tomb::ITEM_ROT_Y) = static_cast<int16_t>(way * 0x1555);
            her(tomb::ITEM_ROT_X) = static_cast<int16_t>((way % 3 - 1) * 0x2800);
            hold(tomb::IN_JUMP, 150);
            const int32_t x = at<int32_t>(g_her, tomb::ITEM_POS_X), y = at<int32_t>(g_her, tomb::ITEM_POS_Y), z = at<int32_t>(g_her, tomb::ITEM_POS_Z);
            if (x < 1024 || x > 3072 || z < 1024 || z > 3072 || y < -4096 || y > 0) printf("    way %d: out at %d %d %d\n", way, x, y, z);
            CHECK(x >= 1024 && x <= 3072 && z >= 1024 && z <= 3072 && y >= -4096 && y <= 0);
            CHECK(her_info(tomb::INFO_WATER_STATUS) == 1 && her(tomb::ITEM_ANIM) == tomb::ANIM_GLIDE && room_flags(0) == 0);
        }
        // A small medipack right before her, in the air.
        uint8_t* const thing = item_at(5);
        void*& collides = at<void*>(g_base + tomb::now->objects + O.medi * tomb::OBJECT_STRIDE, 0x40);
        void* const was = collides;
        static int16_t size[128] = {-50, 50, -50, 50, -50, 50};   // (its model: the game marks the place it lies at)
        for (int i = 0; i < kAnims; ++i) at<int16_t*>(g_anims.data(), i * tomb::ANIM_STRIDE) = size, at<int16_t>(g_anims.data(), i * tomb::ANIM_STRIDE + 8) = 1;
        std::vector<void*> sizes;
        for (int o = 0; o < tomb::now->object_count; ++o)
            sizes.push_back(std::exchange(at<void*>(g_base + tomb::now->objects + o * tomb::OBJECT_STRIDE, tr1 ? 8 : 0x18), size));
        collides = g_base + (tr1 ? where(0x38D30, 0x38AF0, 0x38D30) : tr2 ? where(0x65B00, 0x66160, 0x65D30) : where(0x99A90, 0x980F0, 0x993B0));
        stand();
        at<int32_t>(g_her, tomb::ITEM_POS_X) = at<int32_t>(g_her, tomb::ITEM_POS_Z) = 2048;
        at<int32_t>(g_her, tomb::ITEM_POS_Y) = -1500;
        hold(0, 3);
        memset(thing, 0, tomb::ITEM_STRIDE);
        at<int16_t>(thing, tomb::ITEM_OBJECT) = static_cast<int16_t>(O.medi);
        at<int16_t>(thing, tomb::ITEM_NEXT_ITEM) = -1;
        at<uint16_t>(thing, tomb::ITEM_FLAGS) = 0x20;
        memcpy(thing + tomb::ITEM_POS_X, g_her + tomb::ITEM_POS_X, 12);
        at<int32_t>(thing, tomb::ITEM_POS_Z) += 250;
        at<int32_t>(thing, tomb::ITEM_POS_Y) += 200;
        at<int16_t>(room_at(0), tomb::ROOM_ITEM_LIST) = 5;
        hold(0, 10);
        CHECK(her(tomb::ITEM_STATE) == tomb::ST_GLIDE);
        int reached = 0;
        for (int i = 0; i < 60 && !reached; ++i) {
            hold(tomb::IN_ACTION, 1);
            if (her(tomb::ITEM_STATE) == 39) reached = i + 1;
        }
        hold(0, 70);
        const bool taken = at<int16_t>(room_at(0), tomb::ROOM_ITEM_LIST) == -1 || (at<uint16_t>(thing, tomb::ITEM_FLAGS) & 6) == 6;
        printf("    a medipack in the air: she reaches for it after %d ticks, taken %d, then anim %d\n", reached, taken, her(tomb::ITEM_ANIM));
        CHECK(reached && taken && her(tomb::ITEM_ANIM) == tomb::ANIM_GLIDE);
        collides = was;
        for (int o = 0; o < tomb::now->object_count; ++o) at<void*>(g_base + tomb::now->objects + o * tomb::OBJECT_STRIDE, tr1 ? 8 : 0x18) = sizes[static_cast<size_t>(o)];
        at<int16_t>(room_at(0), tomb::ROOM_ITEM_LIST) = -1;
        memset(thing, 0, tomb::ITEM_STRIDE);
        only({});                                    // off: she falls
        const int32_t height = at<int32_t>(g_her, tomb::ITEM_POS_Y);
        hold(0, 8);
        printf("    off: water status %d, from %d down to %d\n", her_info(tomb::INFO_WATER_STATUS), height, at<int32_t>(g_her, tomb::ITEM_POS_Y));
        CHECK(her_info(tomb::INFO_WATER_STATUS) == 0 && (her_flags() & tomb::ITEM_AIRBORNE) && at<int32_t>(g_her, tomb::ITEM_POS_Y) > height + 50);
        stub(P.sound1, reinterpret_cast<void*>(+[](int, void*, uint32_t) {}));
        std::fill(g_anims.begin(), g_anims.end(), uint8_t(0));
        game_memory();
        stand();
        tick();
    });
    guarded("FlameControl", [] {                     // a flame where she stands
        static const auto flame = reinterpret_cast<void (*)(int16_t)>(g_base + tomb::now->flame_control);
        static uint8_t fx[4 * 0x44];
        static int16_t frame[128] = {-100, 100, -750, 0, -100, 100};   // the space she takes up: x, y, z from and to
        for (int i = 0; i < kAnims; ++i) {
            at<int16_t*>(g_anims.data(), i * tomb::ANIM_STRIDE) = frame;
            at<int16_t>(g_anims.data(), i * tomb::ANIM_STRIDE + 8) = 1;
        }
        mem<uint8_t*>(P.effects) = fx;
        if (P.ticks) mem<int32_t>(P.ticks) = 5;         // (the tick, one of those without smoke: that needs more of a level)
        for (const bool on : {false, true}) {
            only({});
            if (on) only({"fireproof"});
            stand();
            her(tomb::ITEM_FRAME) = 1000 + tomb::ANIM_STOP;
            tick();
            memset(fx, 0, sizeof fx);
            at<int32_t>(fx, 0) = at<int32_t>(fx, 8) = 1536;
            at<int16_t>(fx, 0x2A) = 0xB2;
            flame(0);
            printf("    a flame, fireproof %d: hit points %d\n", on, her(tomb::ITEM_HITPOINTS));
            CHECK((her(tomb::ITEM_HITPOINTS) == 1000) == on && her_info(tomb::INFO_WATER_STATUS) == 0);
        }
    });
    if (tomb::now->fire_control) guarded("FireControl", [] {   // what a flamethrower spits, right at her
        static const auto fire = reinterpret_cast<void (*)(int16_t)>(g_base + tomb::now->fire_control);
        static uint8_t fx[4 * 0x44];
        mem<uint8_t*>(P.effects) = fx;
        for (const bool on : {false, true}) {
            only({});
            if (on) only({"fireproof"});
            stand();
            her(tomb::ITEM_FRAME) = 1000 + tomb::ANIM_STOP;
            tick();
            memset(fx, 0, sizeof fx);
            at<int32_t>(fx, 0) = at<int32_t>(fx, 8) = 1536;
            at<int32_t>(fx, 4) = -300;
            at<int16_t>(fx, 0x36) = 20;              // (in TR3 the ticks it lasts)
            fire(0);
            printf("    a spit of fire, fireproof %d: hit points %d\n", on, her(tomb::ITEM_HITPOINTS));
            CHECK((her(tomb::ITEM_HITPOINTS) == 1000) == on && her_info(tomb::INFO_WATER_STATUS) == 0);
        }
        only({});                                    // God Mode, hardly alive, and fire all the time, drawn or not
        stand();
        her(tomb::ITEM_HITPOINTS) = 2;
        her(tomb::ITEM_FRAME) = 1000 + tomb::ANIM_STOP;
        tick();
        only({"god"});
        tick();
        for (int i = 0; i < 60; ++i) {
            memset(fx, 0, sizeof fx);
            at<int32_t>(fx, 0) = at<int32_t>(fx, 8) = 1536;
            at<int32_t>(fx, 4) = -300;
            at<int16_t>(fx, 0x36) = 20;
            fire(0);
            CHECK(her(tomb::ITEM_HITPOINTS) == 2);
            if (i % 2) tick();
        }
        only({});
        tick();
    });
    guarded("the inventory", [] {
        only({});
        level_items();
        static void* meshes[64] = {};
        if (P.meshes) mem<void**>(P.meshes) = meshes;
        if (P.ring) mem<int16_t>(P.ring) = 0;        // (empty, as when a level begins: in the DLL some are there)
        for (int o = 0; o < tomb::now->object_count; ++o) at<uint16_t>(g_base + tomb::now->objects + o * tomb::OBJECT_STRIDE, 0x56) |= 1;   // loaded
        const auto has = reinterpret_cast<int (*)(int)>(g_base + tomb::now->inv_request);
        CHECK(!has(O.shotgun) && !has(O.medi) && !has(O.key1));
        press("weapons");
        press("items");
        tick();
        printf("    %s; shotgun %d, uzis %d, medipacks %d + %d, key %d, puzzle item %d\n", g_rows.at("given").text.c_str(), has(O.shotgun),
               has(O.uzis), has(O.medi), has(O.big_medi), has(O.key1), has(O.puzzle1));
        CHECK(has(O.pistols) && has(O.shotgun) && has(tomb::now->guns.first + 2) && has(O.uzis));
        CHECK(has(O.medi) == 10 && has(O.big_medi) == 10 && has(O.key1) == 1 && has(O.puzzle1) == 1);
        for (int g = 0; g < tomb::now->guns.count; ++g) CHECK(has(tomb::now->guns.first + g));
        if (const tomb::Boxes& flares = tomb::now->supplies[2]; flares.count) {   // the ones to burn: the number after the box
            printf("    flares: %d\n", has(flares.object + 1));
            CHECK(has(flares.object + 1) >= 25);
        }
        CHECK(gone(1) && gone(2) && !gone(3) && !gone(4) && gone(6) && gone(7));
    });
    guarded("UseItem, and a flare being lit", [] {
        const bool tr1 = tomb::now->bit == TRML_GAME_TR1, tr2 = tomb::now->bit == TRML_GAME_TR2;
        static const auto has = reinterpret_cast<int (*)(int)>(g_base + tomb::now->inv_request);
        static const auto use = reinterpret_cast<void (*)(int16_t)>(g_base + (tr1 ? where(0x2A620, 0x2A490, 0x2A620) : tr2 ? where(0x54420, 0x54350, 0x54770) : where(0x77970, 0x777B0, 0x774A0)));
        static const auto flare = reinterpret_cast<void (*)()>(g_base + (tr2 ? where(0x4DD30, 0x4DC80, 0x4E090) : where(0x6D160, 0x6CC20, 0x6CC90)));
        for (const bool on : {false, true}) {
            stand();
            only({});
            if (on) only({"supplies"});
            tick();
            for (const int o : {O.medi, O.big_medi}) {
                const int had = has(o);
                her(tomb::ITEM_HITPOINTS) = 100;
                use(static_cast<int16_t>(o));
                printf("    medipack %d, infinite items %d: %d hit points, %d left of %d\n", o, on, her(tomb::ITEM_HITPOINTS), has(o), had);
                CHECK(had > 0 && her(tomb::ITEM_HITPOINTS) > 100 && has(o) == (on ? had : had - 1));
            }
            if (tr1) continue;
            static void* meshes[64] = {};
            mem<void**>(tr2 ? where(0x4311D0, 0x430290, 0x42F450) : where(0x4903E0, 0x48D4A0, 0x48E640)) = meshes;
            const int box = tomb::now->supplies[2].object, had = has(box);
            her_info(0x118) = 0x2D;                  // (the frame before the one in which it is taken)
            flare();
            printf("    flare, infinite items %d: %d left of %d\n", on, has(box), had);
            CHECK(had > 0 && her_info(0x118) == 0x2E && has(box) == (on ? had : had - 1));
            her_info(0x118) = 0;
        }
        only({});
        tick();
    });
}

int main(int argc, char** argv) {
    const std::string game = argc > 1 ? argv[1] : "";
    if (game != "1" && game != "2" && game != "3") return puts("cheats_test <1, 2 or 3> [real]"), 2;
    g_build = build_of(game[0] - '0');
    const bool gog = g_build == TRML_BUILD_GOG, gold = g_build == TRML_BUILD_GOLD;
    tomb::now = &tomb::game(1u << (game[0] - '1'), g_build);
    if (game == "1") {                               // (the Gold Edition's: as Steam's)
        if (gog) P = {0x883F0, 0x88E10, 0x419C28, 0x3EE46C, 0, 0, 0};
    } else if (game == "2") {
        O = {135, 136, 138, 146, 149, 150, 193, 174, 190};
        P = {0xA6DD0, 0xA77D0, 0x434EA8, 0x42D3A4, 0x13FEDC, 0x164C28, 0};
        if (gog) P = {0xA6DB0, 0xA77D0, 0x433F68, 0x42C464, 0x13EEDC, 0x163CE8, 0};
        if (gold) P = {0xA6F70, 0xA7970, 0x433128, 0x42B624, 0x13EEDC, 0x163C38, 0};
    } else {
        O = {160, 161, 163, 171, 176, 177, 224, 205, 240};
        P = {0xF2AD0, 0xF34D0, 0x495EC0, 0x485C60, 0x1933F8, 0x1BE224, 0x4903E0};
        if (gog) P = {0xF0A60, 0xF1480, 0x492F80, 0x482D20, 0x1903F8, 0x1BB2E4, 0x48D4A0};
        if (gold) P = {0xF1DF0, 0xF27F0, 0x494120, 0x483EC0, 0x1923F8, 0x1BD214, 0x48E640};
    }
    g_real = argc > 2;
    sound = [](bool high) { g_heard += high ? '+' : '-'; };
    if (g_real) {
        wchar_t path[MAX_PATH];
        GetFullPathNameW((L"..\\original" + std::wstring(game.begin(), game.end()) + L".dll").c_str(), MAX_PATH, path, nullptr);
        g_base = reinterpret_cast<uint8_t*>(LoadLibraryW(path));
        CHECK(g_base != nullptr);
        if (!g_base) return finish();
        if (gold) gold_exe();
        game_memory();
    } else {
        fake_game();
    }
    CHECK(std::string(trml_mod_info()->id) == "cheats" && trml_mod_init(&kHost, nullptr) == 1 && g_tick);
    int toggles = 0;
    for (const auto& [id, r] : g_rows) {
        toggles += r.row.kind == TRML_TOGGLE;
        CHECK(r.enabled);
    }
    const int here = CHEATS - (tomb::now->bit == TRML_GAME_TR1 ? 2 : tomb::now->bit == TRML_GAME_TR2 ? 1 : 0);   // (no sprint, no flares)
    CHECK(toggles == here && g_rows.size() == static_cast<size_t>(here * 2 + 5));
    protection();
    only_in_tr3();
    flying();
    vehicles();
    falling();
    slopes();
    jumps();
    switches();
    ammo();
    if (g_real) {
        real_code();
    } else {
        fake_hooks();
        hits(hook<int(int, int, uint32_t, int, void*)>(tomb::now->hurt_lara));
        fake_weapons();
        fake_giving();
        fake_supplies();
        fake_flares();
        refused_hooks();
    }
    const int code = finish();
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));   // (the game's DLL is not asked to clean up)
}
