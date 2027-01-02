// The cheats mod: its page, and what it does in every tick. The switches are never saved: all off at every start.
#include "cheats.h"

#include <windows.h>

TRML_MOD("cheats", "Cheats", "1.2.0", "TRR Mod", TRML_GAME_TR1 | TRML_GAME_TR2 | TRML_GAME_TR3, TRML_BUILD_STEAM | TRML_BUILD_GOG | TRML_BUILD_GOLD)

using trml::tr;

namespace cheats {

bool on[CHEATS] = {};
uint8_t* base = nullptr;

void pose(uint8_t* item, int16_t anim, int16_t state) {
    const uint8_t* anims = global<uint8_t*>(tomb::now->anims);
    if (!anims) return;
    at<int16_t>(item, tomb::ITEM_ANIM) = anim;
    memcpy(item + tomb::ITEM_FRAME, anims + static_cast<size_t>(anim) * tomb::ANIM_STRIDE + tomb::ANIM_FIRST_FRAME, 2);
    at<int16_t>(item, tomb::ITEM_STATE) = at<int16_t>(item, tomb::ITEM_STATE + 2) = state;
}

void (*sound)(bool) = [](bool high) {
    void* hz = reinterpret_cast<void*>(uintptr_t(high ? 1400 : 700));
    if (HANDLE t = CreateThread(nullptr, 0, [](void* f) -> DWORD { return Beep(static_cast<DWORD>(reinterpret_cast<uintptr_t>(f)), 90); },
                                hz, 0, nullptr))
        CloseHandle(t);
};

}  // namespace cheats

using namespace cheats;

static trml::Value g_switch[CHEATS], g_given;
static bool g_broken[CHEATS] = {};          // its hooks are not in place
static bool not_here(int cheat) {           // this game has nothing of the kind
    return (cheat == SPRINT && !tomb::now->info_sprint) || (cheat == FLARE && !tomb::now->flare_control);
}
static bool g_want_weapons = false, g_want_items = false;

template <int C> static void flip() {
    if (g_broken[C]) return;
    const bool now = !g_switch[C];
    g_switch[C].set(now);
    sound(now);
}

static void want(bool& what) {              // done in the next tick, not while the inventory may be open
    what = true;
    g_given.text("When the game resumes");
}

static void give(const uint8_t* item) {
    if (!g_want_weapons && !g_want_items) return;
    char text[192];
    if (at<int16_t>(const_cast<uint8_t*>(item), tomb::ITEM_HITPOINTS) < 1) {
        snprintf(text, sizeof text, "%s", tr("Not while she is dead"));
        sound(false);
    } else {
        if (g_want_weapons)
            snprintf(text, sizeof text, tr("New guns: %d, plus ammo"), give_weapons());
        if (g_want_items) {
            const Given g = give_items();
            snprintf(text, sizeof text, tr("Medipacks: %d, found: %d"), g.medipacks, g.found);
        }
        sound(true);
    }
    trml::log("given: %s", text);
    g_given.text(text);
    g_want_weapons = g_want_items = false;
}

static void tick(int phase) {
    if (phase == TRML_TICK_PRE)
        for (int i = 0; i < CHEATS; ++i) on[i] = !g_broken[i] && g_switch[i];
    else
        ammo_post();
    uint8_t* item = lara();
    if (!item) return;
    if (phase == TRML_TICK_PRE) {
        give(item);
        protect_pre(item);
        move_pre(item);
        ammo_pre();
        flare_pre();
    } else {
        move_post(item);
        protect_post(item);
    }
}

bool mod_init(trml::Mod& mod) {
    tomb::now = &tomb::game(trml::game(), trml::build());
    base = trml::game_base();
    mod.page("Cheats", "Off at every start, never saved", TRML_CRIMSON);

    struct About {
        const char *id, *key, *name, *desc;
        void (*flip)();
    };
    const About about[CHEATS] = {
        {"god", "god_key", "God Mode",
         "Her health does not drop. Traps, boulders and falls do not kill her.", &flip<GOD>},
        {"air", "air_key", "Infinite Oxygen",
         tomb::now->air_desc, &flip<AIR>},
        {"fireproof", "fireproof_key", "Fireproof",
         "She does not catch fire; flames and lava do not hurt her, lava floors do not kill her.", &flip<FIREPROOF>},
        {"fly", "fly_key", "Fly Mode",
         "She flies anywhere, with the same controls as swimming. She falls when you switch it off.", &flip<FLY>},
        {"feather", "feather_key", "Feather Fall",
         "Long falls slow down to a gentle float and do not hurt. Jumps stay as they are.", &flip<FEATHER>},
        {"footing", "footing_key", "Sure Footing",
         "She does not slide: she stands and walks on steep slopes.", &flip<FOOTING>},
        {"double_jump", "double_jump_key", "Double Jump",
         "Press jump again in the air, once per jump.", &flip<DOUBLE_JUMP>},
        {"infinite_jump", "infinite_jump_key", "Infinite Jump",
         "Press jump in the air as often as you like; hold a direction to go that way.", &flip<INFINITE_JUMP>},
        {"sprint", "sprint_key", "Infinite Sprint",
         "She sprints for as long as you like.", &flip<SPRINT>},
        {"one_hit", "one_hit_key", "One-Hit Kills",
         "Every hit from her weapons kills. Bosses only once they can be hurt.", &flip<ONE_HIT>},
        {"ammo", "ammo_key", "Infinite Ammo",
         "Firing uses up no ammo. An empty gun stays empty.", &flip<AMMO>},
        {"supplies", "supplies_key", "Infinite Items",
         tomb::now->supplies_desc, &flip<SUPPLIES>},
        {"flare", "flare_key", "Everlasting Flares",
         "A lit flare does not go out, in her hand or on the ground. On the ground the last 8 stay lit.", &flip<FLARE>},
    };
    const char* const key_desc = "Switches it without the menu. A high tone: on, a low one: off.";
    auto rows = [&](int from, int to) {
        for (int i = from; i < to; ++i)
            if (!not_here(i)) g_switch[i] = mod.toggle(about[i].id, about[i].name, false, {.desc = about[i].desc, .session = true});
    };

    mod.heading("Protection");
    rows(GOD, FLY);
    mod.heading("Movement");
    rows(FLY, ONE_HIT);

    mod.heading("Weapons and items");
    rows(ONE_HIT, CHEATS);
    const char *const weapons = "Give Weapons", *const items = "Give Items",
               *const button = "Give";
    const char* const weapons_desc = "Every gun this level has, with plenty of ammo.";
    const char* const items_desc = tomb::now->items_desc;
    static void (*const ask_weapons)() = [] { want(g_want_weapons); };
    static void (*const ask_items)() = [] { want(g_want_items); };
    mod.button("weapons", weapons, button, {.desc = weapons_desc, .pressed = ask_weapons});
    mod.button("items", items, button, {.desc = items_desc, .pressed = ask_items});
    g_given = mod.info("given", "Last given", "-");

    // Without the menu these are the only way to switch anything: they are saved.
    mod.heading("Keys (optional)");
    for (int i = 0; i < CHEATS; ++i)
        if (!not_here(i)) mod.key(about[i].key, about[i].name, 0, {.desc = key_desc, .pressed = about[i].flip});
    mod.key("weapons_key", weapons, 0, {.desc = weapons_desc, .pressed = ask_weapons});
    mod.key("items_key", items, 0, {.desc = items_desc, .pressed = ask_items});

    if (!hook_harm(mod)) trml::log("god: hits will show for a moment: the game's code is not as expected (another mod?)");
    g_broken[FIREPROOF] = !hook_fire(mod);
    g_broken[FLY] = !hook_flight(mod);
    g_broken[FOOTING] = !hook_slopes(mod);
    g_broken[ONE_HIT] = !hook_weapons(mod);
    g_broken[SUPPLIES] = !hook_supplies(mod);
    if (!not_here(FLARE)) g_broken[FLARE] = !hook_flares(mod);
    for (int i = 0; i < CHEATS; ++i)
        if (g_broken[i]) {
            trml::log("%s cannot work: the game's code is not as expected (another mod?)", about[i].id);
            g_switch[i].enable(false);
        }
    mod.on_tick(tick);
    return true;
}
