// Infinite Items, Everlasting Flares; Give Weapons, Give Items: between two ticks, as the game's own pickups. What there is to give is in
// games.h.
#include "cheats.h"

#include <iterator>

namespace cheats {

namespace {

int add(int object) { return reinterpret_cast<int (*)(int)>(base + tomb::now->inv_add_item)(object); }
int carried(int object) { return reinterpret_cast<int (*)(int)>(base + tomb::now->inv_request)(object); }

int add(const tomb::Boxes& b) {
    int n = 0;
    for (int i = 0; i < b.count; ++i) n += add(b.object) ? 1 : 0;
    return n;
}

bool collectable(int object) {
    for (const tomb::Range& r : tomb::now->collected)
        if (object >= r.first && object < r.first + r.count) return true;
    return false;
}

// What the game does when she picks something up: counted, added, invisible, out of its room's list.
int collect() {
    uint8_t* rooms = global<uint8_t*>(tomb::now->rooms);
    uint8_t* items = global<uint8_t*>(tomb::now->items);
    if (!rooms || !items) return 0;
    const auto display = reinterpret_cast<void (*)(int16_t, uint8_t*)>(base + tomb::now->display_pickup);
    int got = 0;
    for (int r = 0; r < global<int16_t>(tomb::now->room_count); ++r) {
        int16_t* link = &at<int16_t>(rooms + static_cast<size_t>(r) * tomb::ROOM_SIZE, tomb::ROOM_ITEM_LIST);
        for (int guard = 0; *link >= 0 && guard < 4096; ++guard) {
            uint8_t* item = items + static_cast<size_t>(*link) * tomb::ITEM_STRIDE;
            int16_t& next = at<int16_t>(item, tomb::ITEM_NEXT_ITEM);
            const int16_t object = at<int16_t>(item, tomb::ITEM_OBJECT);
            uint16_t& flags = at<uint16_t>(item, tomb::ITEM_FLAGS);
            if (!collectable(object) || (flags & tomb::ITEM_STATUS_MASK) == tomb::ITEM_STATUS_MASK) {
                link = &next;
                continue;
            }
            if (got < 6) display(object, item);      // (the game has room for twelve)
            ++global<uint8_t>(tomb::now->pickup_stat);
            add(object);                             // (a gun turns others like it in the level into ammo)
            flags |= tomb::ITEM_STATUS_MASK;
            *link = next;
            next = -1;
            ++got;
        }
    }
    return got;
}

// Medipacks and flares: the game takes one from the inventory with this function, when it has done its work or is lit. Keys and
// the like are used up as always.
int (*g_remove)(int) = nullptr;

bool used_up(int object) {
    const auto& s = tomb::now->supplies;
    return object == s[0].object || object == s[1].object || (s[2].count && object == s[2].object);
}

int remove_item(int object) { return on[SUPPLIES] && used_up(object) && carried(object) > 0 ? 1 : g_remove(object); }

// ---- Everlasting Flares ----
// A flare flares up for a second and grows dim before it goes out: it is kept at an age between the two, and has most of its
// time left when the cheat goes off. Those on the ground take up places among the items of the level, which harpoons and
// grenades in flight need too: only the last ones thrown are kept, and the others burn down.

constexpr int BURNING = 60, KEPT = 8;
int g_lying = 0;                                     // on the ground, seen in this tick
void (*g_flare)(int16_t) = nullptr;

void flare(int16_t n) {
    uint8_t* items = global<uint8_t*>(tomb::now->items);
    if (on[FLARE] && items && n >= 0 && g_lying++ < KEPT) {
        uint32_t& age = at<uint32_t>(items + static_cast<size_t>(n) * tomb::ITEM_STRIDE, tomb::ITEM_FLARE_AGE);
        if ((age & 0x7FFF) > BURNING) age = (age & ~0x7FFFu) | BURNING;
    }
    g_flare(n);
}

}  // namespace

void flare_pre() {
    g_lying = 0;
    if (!on[FLARE] || !tomb::now->flare_control) return;
    int16_t& age = at<int16_t>(info(), tomb::INFO_FLARE_AGE);
    if (age > BURNING) age = BURNING;
}

bool hook_flares(trml::Mod& mod) {
    const uint32_t rva = tomb::now->flare_control;
    if (tomb::now->bit == TRML_GAME_TR2) return mod.hook(rva, {0x40, 0x53, 0x55, 0x56, 0x57}, &flare, &g_flare);
    return mod.hook(rva, {0x48, 0x89, 0x5C, 0x24, 0x20}, &flare, &g_flare);
}

bool hook_supplies(trml::Mod& mod) {
    return mod.hook(tomb::now->inv_remove_item, {0x48, 0x89, 0x74, 0x24, 0x08}, &remove_item, &g_remove);
}

int give_weapons() {
    int guns = 0;
    const tomb::Range all = tomb::now->guns;
    for (int g = all.first; g < all.first + all.count; ++g) {
        if (carried(g)) continue;
        add(g);                                      // (its answer says nothing: 0 for a gun in TR1)
        guns += carried(g) ? 1 : 0;
    }
    for (const tomb::Boxes& b : tomb::now->ammo) add(b);
    return guns;
}

Given give_items() {
    const auto& s = tomb::now->supplies;
    const int medipacks = add(s[0]) + add(s[1]);
    for (size_t i = 2; i < std::size(s); ++i) add(s[i]);
    return {medipacks, collect()};
}

}  // namespace cheats
