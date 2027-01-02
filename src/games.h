// What the mod knows of each game: addresses in its DLL (offsets from where it is loaded), object numbers. The structures and
// Lara's animations are the same in all three. For Steam build 25209630: tomb1.dll with SHA-256 979990f9...1687, tomb2.dll with
// c91e8fe7...3d1a, tomb3.dll with 067a1861...2e30; and for GOG build 60089001912254513: 5bb06d27...2d3b, 961b9e39...ee46,
// 76f41250...b964. The loader starts no mod with any other build.
// TR1's come from Tomb Raider Remastered Remastered (src/game_tr1.h; linerec, MIT), found there by reverse engineering; those
// of TR2 and TR3 were found by comparing the DLLs, which are built from much the same code.
// GOG's game is the same code built into other files: the structures are the same, the addresses are not, and a few functions
// begin with other instructions. Its addresses were found by comparing its DLLs with Steam's, function by function, and checked
// against the names in the PDB files it comes with.
// The Gold Edition 1.5.3 is a mod that brings DLLs of its own (409a9010...a4cf, 81257977...914c, 26590be8...6d6b): Steam's, with
// code added behind the game's and jumps to it written over some instructions. Its tomb1.dll is the one above, so all of Steam's
// addresses hold; those of TR2 and TR3 are an older build of Steam's, and their addresses were found as GOG's were, from Steam's
// and from GOG's, which had to agree. A few functions begin as GOG's do there, and Lara's bubbles with a jump of the Gold Edition's.
#pragma once
#include <cstdint>

#include "../sdk/trml.h"

namespace tomb {

// The exe's table of callbacks and shared fields.
constexpr uint32_t IFACE_FLAGS   = 0x854;         // uint8, bit 1 = Modern Controls...
constexpr uint32_t IFACE_SCHEME  = 0x344;         // int32: ...unless this is 3
constexpr uint32_t IN_FORWARD = 0x1, IN_BACK = 0x2, IN_LEFT = 0x4 | 0x400, IN_RIGHT = 0x8 | 0x800, IN_JUMP = 0x10, IN_ACTION = 0x40;
// LARA_INFO
constexpr uint32_t INFO_GUN_STATUS   = 0x02;      // int16: 0 hands free, 1 busy (climbing, dying), 2 drawing, 3 putting away, 4 ready
constexpr uint32_t INFO_WATER_STATUS = 0x0C;      // int16: 0 dry, 1 under water, 2 at the surface, 3 the old fly cheat's (LaraControl makes it 0), 4 (TR2, 3) wading
constexpr uint32_t INFO_AIR          = 0x16;      // int16: at most 0x708 or 0xA8C, as the game is set
constexpr uint32_t INFO_CURRENT      = 0x1C;      // int16: not 0 = the water sweeps her along
constexpr uint32_t INFO_FLARE_AGE    = 0x26;      // int16 (TR2, 3): ticks the flare in her hand has burned; it goes out at 900 or 1800
constexpr int16_t  LARA_MAX_HITPOINTS = 1000, MAX_WARMTH = 0x258, MAX_SPRINT = 120;
// COLL
constexpr uint32_t COLL_TILT_X = 0x88;                                             // int8
constexpr uint32_t COLL_FLAGS  = 0x8C;                                             // uint16
constexpr uint16_t COLL_SLOPES_ARE_WALLS = 3, COLL_SLOPES_ARE_PITS = 4, COLL_LAVA_IS_PIT = 8;
// ROOM. Its sectors: (xi, zi) is number zi + xi * ROOM_NZ, 1024 units each.
constexpr uint32_t ROOM_SIZE      = 0xA8;
constexpr uint32_t ROOM_SECTORS   = 0x10;         // SECTOR*
constexpr uint32_t ROOM_NZ        = 0x3C;         // int16
constexpr uint32_t ROOM_NX        = 0x3E;         // int16
constexpr uint32_t ROOM_ITEM_LIST = 0x60;         // int16: the first item in the room, -1 none
constexpr uint32_t ROOM_FLIPPED   = 0x64;         // int16: its flip-map twin (the unused half), -1 none
constexpr uint32_t ROOM_FLAGS     = 0x66;         // uint16, bit 0 = water
// SECTOR. Heights in clicks of 256 units; floor -127 = a wall. A shut door makes its sectors walls until it opens.
constexpr uint32_t SECTOR_STRIDE   = 0x0C;
constexpr uint32_t SECTOR_PIT      = 0x08;        // uint8: the room below, 255 none
constexpr uint32_t SECTOR_FLOOR    = 0x09;        // int8
constexpr uint32_t SECTOR_SKY      = 0x0A;        // uint8: the room above
constexpr uint32_t SECTOR_CEILING  = 0x0B;        // int8
// Floor data: an entry's lowest bits are its kind; with the top bit it is the last one of its sector.
constexpr uint16_t FD_KIND = 0x1F, FD_LAVA = 5, FD_LAST = 0x8000;
// ITEM
constexpr uint32_t ITEM_STRIDE    = 0xE50;
constexpr uint32_t ITEM_OBJECT    = 0x10;         // int16
constexpr uint32_t ITEM_STATE     = 0x12;         // int16: its animation state; the state it goes to is the next int16
constexpr uint32_t ITEM_ANIM      = 0x18;         // int16
constexpr uint32_t ITEM_FRAME     = 0x1A;         // int16
constexpr uint32_t ITEM_ROOM      = 0x1C;         // int16
constexpr uint32_t ITEM_NEXT_ITEM = 0x1E;         // int16: the next one in the room
constexpr uint32_t ITEM_SPEED     = 0x22;         // int16 forward, units a tick (running: 47)
constexpr uint32_t ITEM_FALL_SPEED = 0x24;        // int16 downward; a jump starts at -104, +6 a tick; over 140 she is hurt
constexpr uint32_t ITEM_HITPOINTS = 0x26;         // int16, under 1 = dead
constexpr uint32_t ITEM_POS_X     = 0x58;         // int32; y grows downward
constexpr uint32_t ITEM_POS_Y     = 0x5C;
constexpr uint32_t ITEM_POS_Z     = 0x60;
constexpr uint32_t ITEM_ROT_X     = 0x64;         // int16: 65536 = 360 degrees
constexpr uint32_t ITEM_ROT_Y     = 0x66;         // int16: 0 = +z, 0x4000 = +x
constexpr uint32_t ITEM_FLAGS     = 0x1E4;        // uint16
constexpr uint32_t ITEM_FLARE_AGE = 0x50;         // uint32, only a flare's: the same, in the lowest 15 bits
constexpr uint32_t ITEM_TONY_PHASE = 0x40;        // int16, only his: 2 = he fights, and can be hurt
constexpr uint16_t ITEM_STATUS_MASK = 0x06;       // 0 not active yet, 2 active, 4 done, 6 invisible
constexpr uint16_t ITEM_AIRBORNE  = 0x08;
constexpr uint16_t ITEM_HIT       = 0x10;         // hurt in this tick
// OBJECT_INFO, ANIM
constexpr uint32_t OBJECT_STRIDE     = 0x900;
constexpr uint32_t ANIM_STRIDE       = 0x28;
constexpr uint32_t ANIM_FIRST_FRAME  = 0x14;      // int16
constexpr int16_t  ANIM_STOP = 11, ANIM_FALL_FORWARD = 34, ANIM_TREAD = 108,   // Lara's: standing; falling, as out of water;
                  ANIM_GLIDE = 87, ANIM_CROUCH = 222;                          // floating, gliding under water; crouching (TR3)
enum LaraState : int16_t {
    ST_STOP = 2, ST_FORWARD_JUMP = 3, ST_DEATH = 8, ST_FAST_FALL = 9, ST_REACH = 11, ST_TREAD = 13, ST_SWIM = 17, ST_GLIDE = 18, ST_SLIDE = 24, ST_BACK_JUMP = 25,
    ST_RIGHT_JUMP = 26, ST_LEFT_JUMP = 27, ST_UP_JUMP = 28, ST_FALL_BACK = 29, ST_SLIDE_BACK = 32,
    ST_CROUCH = 71, ST_CROUCH_ROLL = 72, ST_CRAWL_STOP = 80, ST_CRAWL = 81, ST_CRAWL_LEFT = 84, ST_CRAWL_RIGHT = 85, ST_CRAWL_BACK = 86   // TR3
};

constexpr int16_t TR1_DOUBLE = 6, TR3_SOPHIA = 57, TR3_TONY = 73;   // object numbers of enemies with rules of their own

struct Boxes { int16_t object, count; };          // so many of it
struct Range { int16_t first, count; };           // the objects first, first + 1...

struct Game {
    uint32_t bit;                  // TRML_GAME_TR1...
    uint32_t lara_control;         // void LaraControl(...)
    uint32_t lara_item;            // ITEM*, null between levels
    uint32_t lara_info;            // LARA_INFO
    uint32_t level_timer;          // int32: ticks played in this level; a save brings its own
    uint32_t iface;                // the exe's table
    // What the poll of this tick gave (its result, and the start of its block). With the keyboard an axis is positive for both
    // directions: the bits say which.
    uint32_t input_flags;          // uint32
    uint32_t input_axes;           // int16 left/right, forward/back; 256 = all the way
    uint32_t move_ref_yaw;         // int16: the camera's yaw, which Modern Controls steer by
    // The level.
    uint32_t room_count;           // int16
    uint32_t rooms;                // ROOM*
    uint32_t floor_data;           // uint16*
    uint32_t items;                // ITEM*
    uint32_t anims;                // ANIM*
    uint32_t objects;              // OBJECT_INFO[object_count]
    int      object_count;
    uint32_t inv_request;          // int (int object): how many of it she carries
    uint32_t inv_add_item;         // int (int object): only what this level has a model for; ammo of a gun she has goes to its
                                   // counter in LARA_INFO
    uint32_t inv_remove_item;      // int (int object): one fewer; 0 = she had none. Hooked
    uint32_t display_pickup;       // void (int16 object, ITEM*): the picture in the corner
    uint32_t pickup_stat;          // uint8: picked up in this level
    // What happens to her. All of these are hooked, but for one.
    uint32_t above_water;          // void (ITEM*): LaraControl has it move her on her feet or in the air
    uint32_t under_water;          // void (ITEM*): ...and this with water status 1. Called
    uint32_t swim_coll;            // TR2, 3: void (ITEM*, COLL*): part of this; with water status 3 it does not look at how deep the
                                   // water is, which stops her where there is none
    uint32_t air_bar;              // void (int percent): draws it
    uint32_t bubbles;              // void (ITEM*): out of her mouth: a command in some of her animations
    uint32_t test_slide;           // int (ITEM*, COLL*): on a slope of 3 or more starts the slide, returns 1
    uint32_t coll_info;            // void (COLL*, int x, y, z, int16 room, int height): what is around her
    uint32_t flame_control;        // void (int16 fx): a flame; hurts her near it, sets her alight very near, and on her hurts
                                   // every tick; not with water status 3, which puts it out
    uint32_t lava_fx_control;      // not TR3: void (int16 fx): a drop of lava; hurts her where it lands
    uint32_t lava_burn;            // TR1: void (ITEM*): on a lava floor: kills her, ten flames stuck to her
    uint32_t test_triggers;        // TR2, 3: void (uint16* floor data, int heavy): the same is part of this; heavy: not hers
    uint32_t fire_control;         // TR2, 3: void (int16 fx): what a flamethrower spits; as a flame, but not with water status 3
    uint32_t weapon_hit;           // void (ITEM*, int16 gun, int damage): before a hit of hers takes hit points from it
    uint32_t flare_control;        // TR2, 3: void (int16 item): a flare on the ground, once a tick, the last one thrown first
    uint32_t hurt_lara;            // int (int damage, int the same in another mode, uint time, bool, ITEM* by): takes it from her
                                   // hit points, under 0 = all of them; returns what it took
    // LARA_INFO, only TR2 and 3:
    uint32_t info_vehicle;         // int16: the item she rides, -1 none
    uint32_t info_flags;           // uint16
    // LARA_INFO, only TR3:
    uint32_t info_poison;          // int16: takes health while it is 16 or more
    uint32_t info_electric;        // int16: not 0 = electrocuted, for good
    uint32_t info_warmth;          // int16: what is left of it in icy water; then that takes health
    uint32_t info_sprint;          // int16: what is left of her sprint; at MAX_SPRINT its bar is not drawn
    uint32_t rounds[7];            // LARA_INFO, int32 each: what the guns have left, but for the pistols, which are never empty
    uint32_t harpoons;             // which of these are the harpoons: after every shot that leaves a multiple of 4 she reloads
    // What there is to give.
    Range guns;
    Boxes ammo[7], supplies[4];    // supplies: the first two are the medipacks
    Range collected[8];            // what Give Items picks up
    const char *items_desc, *air_desc, *supplies_desc;
    uint32_t build = TRML_BUILD_STEAM;   // TRML_BUILD_...: whose game this is
};
constexpr const char AIR_DESC[] = "She never runs out of breath under water.";
constexpr const char SUPPLIES_DESC[] = "Medipacks and flares are not used up when she uses them.";
constexpr uint16_t INFO_EXTRA_ANIM = 4;           // info_flags: an animation of its own (a shark has her...)

inline constexpr Game TR1 = {
    TRML_GAME_TR1, 0x299D0, 0x33EA90, 0x33E8E0, 0x4F4BD0, 0x420D70, 0x420A74, 0x420CC0, 0x420CC4, 0x420C30, 0x420D68, 0x420A60, 0x420D78,
    0x420D80, 0x420DA0, 191, 0x1FED0, 0x1F7D0, 0x1FF80, 0x54730, 0x4F4BE6, 0x21250, 0x2C840, 0, 0x71300, 0x14570, 0x266A0, 0x6890, 0x47B60, 0x48470, 0x48120, 0, 0, 0x48B40, 0, 0x5AEF0, 0, 0, 0, 0, 0, 0,
    {0x148, 0x150, 0x158}, 0,                                   // magnums, uzis, shotgun
    {84, 4},                                                    // pistols, shotgun, magnums, uzis
    {{89, 20}, {90, 10}, {91, 10}}, {{93, 10}, {94, 10}},
    {{84, 4}, {89, 3}, {93, 2}, {110, 4}, {126, 1}, {129, 4}, {141, 2}},   // puzzle items 110, lead bar 126, keys 129
    "Medipacks, and everything still lying in this level, keys too. Not the Scion.", AIR_DESC,   // (that ends the level or starts a scene)
    "Medipacks are not used up when she uses them."};

inline constexpr Game TR2 = {
    TRML_GAME_TR2, 0x53640, 0x37CBB0, 0x37CA00, 0x532D2C, 0x434EB0, 0x434EA0, 0x434D60, 0x434D64, 0x434D30, 0x45EEE0, 0x434B58, 0x532700,
    0x45EEE8, 0x45EF00, 265, 0x3AF80, 0x3A650, 0x3B030, 0x85F70, 0x532D42, 0x3E470, 0x59F60, 0x5AA20, 0xA2560, 0x1DD20, 0x45BF0, 0x9E10, 0x7D040, 0x7D920, 0, 0xE040, 0x5CF70, 0x7DEA0, 0x4E240, 0x8C3F0, 0x28,
    0x3C, 0, 0, 0, 0,
    {0x148, 0x150, 0x158, 0x160, 0x168, 0x178}, 0x160,         // automatics, uzis, shotgun, harpoon, grenades, M16
    {135, 7},                                                   // pistols, shotgun, automatics, uzis, harpoon, M16, grenades
    {{143, 20}, {144, 10}, {145, 10}, {146, 10}, {147, 10}, {148, 10}}, {{149, 10}, {150, 10}, {151, 5}},   // (151: flares)
    {{135, 7}, {143, 6}, {149, 3}, {174, 4}, {193, 4}, {205, 2}},   // puzzle items 174, keys 193
    "Medipacks, flares, and everything still lying in this level, keys too. Not the secrets.", AIR_DESC, SUPPLIES_DESC};

inline constexpr Game TR3 = {
    TRML_GAME_TR3, 0x76830, 0x3D6AD0, 0x3D6920, 0x594E28, 0x496C58, 0x496C54, 0x496C20, 0x496C24, 0x495E30, 0x496D00, 0x495C58, 0x4C0D28,
    0x4C0D30, 0x4C0D40, 376, 0x4FD40, 0x4F2C0, 0x4FDF0, 0xCFD70, 0x594E3E, 0x58DC0, 0x83B10, 0x83730, 0xEF750, 0x37170, 0x57270, 0x16F40, 0xBF8E0, 0, 0, 0x234C0, 0x27680, 0xC4E50, 0x6D660, 0xF40A0, 0x28,
    0x3C, 0x30, 0x32, 0x36, 0x34,
    {0x148, 0x150, 0x158, 0x160, 0x168, 0x170, 0x178}, 0x160,  // Desert Eagle, uzis, shotgun, harpoon, rockets, grenades, MP5
    {160, 8},                                                   // pistols, shotgun, Desert Eagle, uzis, harpoon, MP5, rockets, grenades
    {{169, 20}, {170, 10}, {171, 10}, {172, 10}, {173, 10}, {174, 10}, {175, 10}}, {{176, 10}, {177, 10}, {178, 5}},   // (178: flares)
    {{160, 8}, {169, 7}, {176, 3}, {205, 4}, {224, 4}, {236, 2}},   // puzzle items 205, keys 224, quest items 236; not the save
                                                                    // crystals 180, nor the artefacts 240 (those end the level)
    "Medipacks, flares, and everything still lying in this level, keys too. Not the artefacts.",
    "She never runs out of breath under water, and icy water does not chill her.", SUPPLIES_DESC};

// GOG's: all but the addresses is as in Steam's.
inline constexpr Game TR1_GOG = [] {
    Game g = TR1;
    g.build = TRML_BUILD_GOG;
    g.lara_control = 0x29840; g.lara_item = 0x33DB50; g.lara_info = 0x33D9A0; g.level_timer = 0x4F3C90; g.iface = 0x41FE30; g.input_flags = 0x41FB34;
    g.input_axes = 0x41FD80; g.move_ref_yaw = 0x41FD84; g.room_count = 0x41FCF0; g.rooms = 0x41FE28; g.floor_data = 0x41FB20; g.items = 0x41FE38;
    g.anims = 0x41FE40; g.objects = 0x41FE60; g.inv_request = 0x1FD90; g.inv_add_item = 0x1F6A0; g.inv_remove_item = 0x1FE40; g.display_pickup = 0x54740;
    g.pickup_stat = 0x4F3CA6; g.above_water = 0x21110; g.under_water = 0x2C6A0; g.air_bar = 0x70E20; g.bubbles = 0x14550; g.test_slide = 0x26560;
    g.coll_info = 0x6880; g.flame_control = 0x47C70; g.lava_fx_control = 0x48580; g.lava_burn = 0x48230; g.weapon_hit = 0x48C50; g.hurt_lara = 0x5AF00;
    return g;
}();
inline constexpr Game TR2_GOG = [] {
    Game g = TR2;
    g.build = TRML_BUILD_GOG;
    g.lara_control = 0x53570; g.lara_item = 0x37BC70; g.lara_info = 0x37BAC0; g.level_timer = 0x531DEC; g.iface = 0x433F70; g.input_flags = 0x433F60;
    g.input_axes = 0x433E20; g.move_ref_yaw = 0x433E24; g.room_count = 0x433DF0; g.rooms = 0x45DFA0; g.floor_data = 0x433C18; g.items = 0x5317C0;
    g.anims = 0x45DFA8; g.objects = 0x45DFC0; g.inv_request = 0x3AFA0; g.inv_add_item = 0x3A690; g.inv_remove_item = 0x3B050; g.display_pickup = 0x86430;
    g.pickup_stat = 0x531E02; g.above_water = 0x3E480; g.under_water = 0x5A610; g.swim_coll = 0x5B0D0; g.air_bar = 0xA2540; g.bubbles = 0x1DC70;
    g.test_slide = 0x45BC0; g.coll_info = 0x9DC0; g.flame_control = 0x7D550; g.lava_fx_control = 0x7DE30; g.test_triggers = 0xE010; g.fire_control = 0x5D620;
    g.weapon_hit = 0x7E3A0; g.flare_control = 0x4E190; g.hurt_lara = 0x8C8C0;
    return g;
}();
inline constexpr Game TR3_GOG = [] {
    Game g = TR3;
    g.build = TRML_BUILD_GOG;
    g.lara_control = 0x76670; g.lara_item = 0x3D3B90; g.lara_info = 0x3D39E0; g.level_timer = 0x591EE8; g.iface = 0x493D18; g.input_flags = 0x493D14;
    g.input_axes = 0x493CE0; g.move_ref_yaw = 0x493CE4; g.room_count = 0x492EF0; g.rooms = 0x493DC0; g.floor_data = 0x492D18; g.items = 0x4BDDE8;
    g.anims = 0x4BDDF0; g.objects = 0x4BDE00; g.inv_request = 0x4FA60; g.inv_add_item = 0x4EFF0; g.inv_remove_item = 0x4FB10; g.display_pickup = 0xCE190;
    g.pickup_stat = 0x591EFE; g.above_water = 0x58980; g.under_water = 0x821E0; g.swim_coll = 0x81E00; g.air_bar = 0xED720; g.bubbles = 0x37030;
    g.test_slide = 0x56E40; g.coll_info = 0x16D30; g.flame_control = 0xBDE60; g.test_triggers = 0x23390; g.fire_control = 0x27590; g.weapon_hit = 0xC33D0;
    g.flare_control = 0x6D120; g.hurt_lara = 0xF1FE0;
    return g;
}();

// The Gold Edition's: TR1's are Steam's.
inline constexpr Game TR1_GOLD = [] {
    Game g = TR1;
    g.build = TRML_BUILD_GOLD;
    return g;
}();
inline constexpr Game TR2_GOLD = [] {
    Game g = TR2;
    g.build = TRML_BUILD_GOLD;
    g.lara_control = 0x53990; g.lara_item = 0x37AE30; g.lara_info = 0x37AC80; g.level_timer = 0x530FAC; g.iface = 0x433130; g.input_flags = 0x433120;
    g.input_axes = 0x432FE0; g.move_ref_yaw = 0x432FE4; g.room_count = 0x432FB0; g.rooms = 0x45D160; g.floor_data = 0x432DD8; g.items = 0x530980;
    g.anims = 0x45D168; g.objects = 0x45D180; g.inv_request = 0x3B460; g.inv_add_item = 0x3AB30; g.inv_remove_item = 0x3B510; g.display_pickup = 0x86280;
    g.pickup_stat = 0x530FC2; g.above_water = 0x3E950; g.under_water = 0x5A2B0; g.swim_coll = 0x5AD70; g.air_bar = 0xA2700; g.bubbles = 0x1E1F0;
    g.test_slide = 0x45F70; g.coll_info = 0xA3C0; g.flame_control = 0x7D1E0; g.lava_fx_control = 0x7DAC0; g.test_triggers = 0xE5A0; g.fire_control = 0x5D2C0;
    g.weapon_hit = 0x7E040; g.flare_control = 0x4E5A0; g.hurt_lara = 0x8C580;
    return g;
}();
inline constexpr Game TR3_GOLD = [] {
    Game g = TR3;
    g.build = TRML_BUILD_GOLD;
    g.lara_control = 0x76360; g.lara_item = 0x3D4D30; g.lara_info = 0x3D4B80; g.level_timer = 0x593088; g.iface = 0x494EB8; g.input_flags = 0x494EB4;
    g.input_axes = 0x494E80; g.move_ref_yaw = 0x494E84; g.room_count = 0x494090; g.rooms = 0x494F60; g.floor_data = 0x493EB8; g.items = 0x4BEF88;
    g.anims = 0x4BEF90; g.objects = 0x4BEFA0; g.inv_request = 0x4FC00; g.inv_add_item = 0x4F180; g.inv_remove_item = 0x4FCB0; g.display_pickup = 0xCF0D0;
    g.pickup_stat = 0x59309E; g.above_water = 0x58A20; g.under_water = 0x83640; g.swim_coll = 0x83260; g.air_bar = 0xEEA70; g.bubbles = 0x37060;
    g.test_slide = 0x57050; g.coll_info = 0x16F20; g.flame_control = 0xBF190; g.test_triggers = 0x23400; g.fire_control = 0x275B0; g.weapon_hit = 0xC4700;
    g.flare_control = 0x6D190; g.hurt_lara = 0xF33A0;
    return g;
}();

// trml::game() and trml::build() say which one runs.
constexpr const Game& game(uint32_t bit, uint32_t build) {
    const Game* const of[3][3] = {{&TR1, &TR1_GOG, &TR1_GOLD}, {&TR2, &TR2_GOG, &TR2_GOLD}, {&TR3, &TR3_GOG, &TR3_GOLD}};
    return *of[bit == TRML_GAME_TR3 ? 2 : bit == TRML_GAME_TR2 ? 1 : 0][build == TRML_BUILD_GOLD ? 2 : build == TRML_BUILD_GOG ? 1 : 0];
}

inline const Game* now = &TR1;     // the one that runs: set once, as the mod starts

}  // namespace tomb
