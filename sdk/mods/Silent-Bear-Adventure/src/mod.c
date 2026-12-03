#include "bearite_api.h"
#include "bearite_il2cpp.h"

#define NS_GAME ""

#define CFG_PLAYER_CLASS      "PlayerBearController"
#define CFG_PLAYER_SPEED_GET  "get_moveSpeed"
#define CFG_PLAYER_HP_SET     "set_health"

#define CFG_ENEMY_CLASS       "EnemyAI"
#define CFG_ENEMY_SIGHT_GET   "get_sightRange"

#define CFG_BOSS_CLASS        "BossController"
#define CFG_BOSS_HP_GET       "get_maxHealth"
#define CFG_BOSS_SPEED_GET    "get_moveSpeed"
#define CFG_BOSS_DAMAGE_GET   "get_damage"

static const BeariteApi* g_api;
static const char* g_id;

static float cfg(const char* key, float def) {
    return (float)g_api->get_float(g_id, key, def);
}

static float (*orig_player_speed)(void*, const void*);
static float hook_player_speed(void* self, const void* m) {
    return orig_player_speed(self, m) * cfg("speed_mult", 1.3f);
}

static void (*orig_player_hp)(void*, int, const void*);
static void hook_player_hp(void* self, int value, const void* m) {
    if (g_api->get_bool(g_id, "one_hp", 1) && value > 1) value = 1;
    orig_player_hp(self, value, m);
}

static float (*orig_enemy_sight)(void*, const void*);
static float hook_enemy_sight(void* self, const void* m) {
    return orig_enemy_sight(self, m) * cfg("vision_mult", 3.0f);
}

static float (*orig_boss_hp)(void*, const void*);
static float hook_boss_hp(void* self, const void* m) {
    return orig_boss_hp(self, m) * cfg("boss_hp_mult", 2.0f);
}

static float (*orig_boss_speed)(void*, const void*);
static float hook_boss_speed(void* self, const void* m) {
    return orig_boss_speed(self, m) * cfg("boss_speed_mult", 1.5f);
}

static float (*orig_boss_damage)(void*, const void*);
static float hook_boss_damage(void* self, const void* m) {
    return orig_boss_damage(self, m) * cfg("boss_damage_mult", 2.0f);
}

__attribute__((visibility("default")))
void bearite_mod_init(const BeariteApi* api, const char* mod_id) {
    g_api = api;
    g_id = mod_id;
    api->log(mod_id, "Silent Bear Adventure: init");

    if (!bearite_il2cpp_init(api)) {
        api->log(mod_id, "IL2CPP not ready, hooks not installed");
        return;
    }

    bearite_hook_method(api, mod_id, NS_GAME, CFG_PLAYER_CLASS, CFG_PLAYER_SPEED_GET, 0,
                        (void*)hook_player_speed, (void**)&orig_player_speed);
    bearite_hook_method(api, mod_id, NS_GAME, CFG_PLAYER_CLASS, CFG_PLAYER_HP_SET, 1,
                        (void*)hook_player_hp, (void**)&orig_player_hp);
    bearite_hook_method(api, mod_id, NS_GAME, CFG_ENEMY_CLASS, CFG_ENEMY_SIGHT_GET, 0,
                        (void*)hook_enemy_sight, (void**)&orig_enemy_sight);
    bearite_hook_method(api, mod_id, NS_GAME, CFG_BOSS_CLASS, CFG_BOSS_HP_GET, 0,
                        (void*)hook_boss_hp, (void**)&orig_boss_hp);
    bearite_hook_method(api, mod_id, NS_GAME, CFG_BOSS_CLASS, CFG_BOSS_SPEED_GET, 0,
                        (void*)hook_boss_speed, (void**)&orig_boss_speed);
    bearite_hook_method(api, mod_id, NS_GAME, CFG_BOSS_CLASS, CFG_BOSS_DAMAGE_GET, 0,
                        (void*)hook_boss_damage, (void**)&orig_boss_damage);
}
