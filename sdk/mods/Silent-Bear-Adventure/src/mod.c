#include <stdint.h>
#include <string.h>
#include "bearite_api.h"
#include "bearite_il2cpp.h"

#define NS_GAME ""

#define CFG_PLAYER_CLASS      "PlayerBearController"
#define CFG_PLAYER_SPEED_GET  "get_moveSpeed"

#define CFG_ENEMY_CLASS       "EnemyBase"
#define CFG_ENEMY_SIGHT_GET   "get_sightRange"

#define CFG_BOSS_CLASS        "BossBase"
#define CFG_BOSS_HP_GET       "get_maxHealth"
#define CFG_BOSS_SPEED_GET    "get_moveSpeed"
#define CFG_BOSS_DAMAGE_GET   "get_damage"

#define DAMAGE_MULT       6.0f
#define PLAYER_SPEED_MULT 0.3f
#define ENEMY_SIGHT_MULT  3.0f
#define BOSS_HP_MULT      2.0f
#define BOSS_SPEED_MULT   1.5f
#define BOSS_DAMAGE_MULT  6.0f

static int (*hp_get)(void*, const void*);
static const void* hp_get_mi;
static void (*orig_set_health)(void*, int, const void*);

static void hook_set_health(void* self, int value, const void* m) {
    int cur = hp_get ? hp_get(self, hp_get_mi) : value;
    if (value < cur) {
        int total = (int)((float)(cur - value) * DAMAGE_MULT + 0.5f);
        value = cur - total;
        if (value < 0) value = 0;
    }
    if (value > 1) value = 1;
    orig_set_health(self, value, m);
}

static void* (*obj_class)(void*);
static const char* (*cls_name)(void*);

static int is_baaren(void* self) {
    if (!obj_class || !cls_name || !self) return 0;
    void* k = obj_class(self);
    const char* n = k ? cls_name(k) : NULL;
    return n && strcmp(n, "FightersBaarenController") == 0;
}

typedef void (*dash_fn)(void*, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                        double, double, double, double, double, double, double, double);
static dash_fn orig_set_dash;

static void hook_set_dash(void* self, uint64_t x1, uint64_t x2, uint64_t x3, uint64_t x4, uint64_t x5,
                          uint64_t x6, uint64_t x7, double d0, double d1, double d2, double d3, double d4,
                          double d5, double d6, double d7) {
    if (is_baaren(self)) return;
    orig_set_dash(self, x1, x2, x3, x4, x5, x6, x7, d0, d1, d2, d3, d4, d5, d6, d7);
}

static float (*orig_player_speed)(void*, const void*);
static float hook_player_speed(void* self, const void* m) {
    return orig_player_speed(self, m) * PLAYER_SPEED_MULT;
}

static float (*orig_enemy_sight)(void*, const void*);
static float hook_enemy_sight(void* self, const void* m) {
    return orig_enemy_sight(self, m) * ENEMY_SIGHT_MULT;
}

static float (*orig_boss_hp)(void*, const void*);
static float hook_boss_hp(void* self, const void* m) {
    return orig_boss_hp(self, m) * BOSS_HP_MULT;
}

static float (*orig_boss_speed)(void*, const void*);
static float hook_boss_speed(void* self, const void* m) {
    return orig_boss_speed(self, m) * BOSS_SPEED_MULT;
}

static float (*orig_boss_damage)(void*, const void*);
static float hook_boss_damage(void* self, const void* m) {
    return orig_boss_damage(self, m) * BOSS_DAMAGE_MULT;
}

__attribute__((visibility("default")))
void bearite_mod_init(const BeariteApi* api, const char* mod_id) {
    api->log(mod_id, "Silent Bear Adventure: init");

    if (!bearite_il2cpp_init(api)) {
        api->log(mod_id, "IL2CPP not ready, hooks not installed");
        return;
    }

    void* mi = bearite_find_method(NS_GAME, "NetworkPlayerController", "GetHealth", 0);
    hp_get_mi = mi;
    hp_get = (int (*)(void*, const void*))bearite_method_code(mi);

    bearite_hook_method(api, mod_id, NS_GAME, "NetworkPlayerController", "SetHealth", 1,
                        (void*)hook_set_health, (void**)&orig_set_health);
    obj_class = (void* (*)(void*))api->il2cpp_symbol("il2cpp_object_get_class");
    cls_name = (const char* (*)(void*))api->il2cpp_symbol("il2cpp_class_get_name");
    bearite_hook_method(api, mod_id, NS_GAME, "FightersPlayerController", "SetDash", 2,
                        (void*)hook_set_dash, (void**)&orig_set_dash);

    bearite_hook_method(api, mod_id, NS_GAME, CFG_PLAYER_CLASS, CFG_PLAYER_SPEED_GET, 0,
                        (void*)hook_player_speed, (void**)&orig_player_speed);
    bearite_hook_method(api, mod_id, NS_GAME, CFG_ENEMY_CLASS, CFG_ENEMY_SIGHT_GET, 0,
                        (void*)hook_enemy_sight, (void**)&orig_enemy_sight);
    bearite_hook_method(api, mod_id, NS_GAME, CFG_BOSS_CLASS, CFG_BOSS_HP_GET, 0,
                        (void*)hook_boss_hp, (void**)&orig_boss_hp);
    bearite_hook_method(api, mod_id, NS_GAME, CFG_BOSS_CLASS, CFG_BOSS_SPEED_GET, 0,
                        (void*)hook_boss_speed, (void**)&orig_boss_speed);
    bearite_hook_method(api, mod_id, NS_GAME, CFG_BOSS_CLASS, CFG_BOSS_DAMAGE_GET, 0,
                        (void*)hook_boss_damage, (void**)&orig_boss_damage);
}
