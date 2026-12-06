#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "bearite_api.h"
#include "bearite_il2cpp.h"

typedef size_t (*fn_count)(void*);
typedef void* (*fn_getcls)(void*, size_t);
typedef const char* (*fn_name)(void*);
typedef void* (*fn_iter)(void*, void**);
typedef int (*fn_argc)(void*);
typedef void* (*fn_ptr)(void*);

static const BeariteApi* A;
static const char* ID;
static int lines_left = 260;
static char buf[380];
static size_t blen = 0;

static fn_count img_count;
static fn_getcls img_class;
static fn_name cls_name, cls_ns, img_name, meth_name, fld_name, type_name;
static fn_iter cls_methods, cls_fields;
static fn_argc meth_argc;
static fn_ptr cls_parent, fld_type, meth_ret;

static void flush_line(void) {
    if (blen && lines_left > 0) {
        A->log(ID, buf);
        lines_left--;
    }
    blen = 0;
    buf[0] = 0;
}

static void emit(const char* s) {
    size_t n = strlen(s);
    if (n > sizeof buf - 4) n = sizeof buf - 4;
    if (blen && blen + n + 2 >= sizeof buf) flush_line();
    if (blen) {
        buf[blen++] = ' ';
    }
    memcpy(buf + blen, s, n);
    blen += n;
    buf[blen] = 0;
}

static const char* short_type(const char* t) {
    if (!t) return "?";
    if (strncmp(t, "System.", 7) == 0) return t + 7;
    if (strncmp(t, "UnityEngine.", 12) == 0) return t + 12;
    return t;
}

static int has_ci(const char* hay, const char* needle) {
    size_t hn = strlen(hay), nn = strlen(needle);
    if (nn > hn) return 0;
    for (size_t i = 0; i + nn <= hn; ++i) {
        size_t j = 0;
        while (j < nn && tolower((unsigned char)hay[i + j]) == needle[j]) ++j;
        if (j == nn) return 1;
    }
    return 0;
}

static int ends_with(const char* s, const char* suf) {
    size_t a = strlen(s), b = strlen(suf);
    return a >= b && strcmp(s + a - b, suf) == 0;
}

static const char* const HIT_WORDS[] = {"speed", "sight", "vision", "detect", "aggro", "health", "damage",
                                        "range", "chase", "target", "attack", NULL};

static int has_any(const char* s, const char* const* w) {
    for (int i = 0; w[i]; ++i)
        if (has_ci(s, w[i])) return 1;
    return 0;
}

static const char* const EXACT[] = {"PlayerBearController", "PlayerControllerBase", "EnemyBase", "BossBase",
                                    "RatAI", "ReindeerAI", NULL};

static int is_exact(const char* n) {
    for (int i = 0; EXACT[i]; ++i)
        if (strcmp(n, EXACT[i]) == 0) return 1;
    return 0;
}

static int descends(void* k, const char* anc) {
    for (int d = 0; d < 12 && k; ++d) {
        k = cls_parent(k);
        if (!k) return 0;
        const char* n = cls_name(k);
        if (n && strcmp(n, anc) == 0) return 1;
    }
    return 0;
}

static void dump_class(void* k) {
    char one[200];
    void* p = cls_parent(k);
    snprintf(one, sizeof one, "SCOUT CLASS %s : %s", cls_name(k), p ? cls_name(p) : "-");
    flush_line();
    emit(one);
    flush_line();

    void* it = NULL;
    void* f;
    emit("SCOUT fields:");
    while ((f = cls_fields(k, &it))) {
        void* t = fld_type ? fld_type(f) : NULL;
        snprintf(one, sizeof one, "%s:%s", fld_name(f), t && type_name ? short_type(type_name(t)) : "?");
        emit(one);
    }
    flush_line();

    it = NULL;
    void* m;
    emit("SCOUT methods:");
    while ((m = cls_methods(k, &it))) {
        void* r = meth_ret ? meth_ret(m) : NULL;
        snprintf(one, sizeof one, "%s/%d>%s", meth_name(m), meth_argc ? meth_argc(m) : -1,
                 r && type_name ? short_type(type_name(r)) : "?");
        emit(one);
    }
    flush_line();
}

static void each_class(void (*cb)(void*, int), int pass) {
    size_t n = 0;
    void** asms = bearite_il2.domain_get_assemblies(bearite_il2.domain_get(), &n);
    if (!asms) return;
    for (size_t i = 0; i < n; ++i) {
        void* img = bearite_il2.assembly_get_image(asms[i]);
        if (!img) continue;
        const char* in = img_name(img);
        if (!in || !has_ci(in, "assembly-csharp")) continue;
        size_t cc = img_count(img);
        for (size_t c = 0; c < cc; ++c) {
            void* k = img_class(img, c);
            if (k) cb(k, pass);
        }
    }
}

static void pass_dump(void* k, int pass) {
    (void)pass;
    const char* nm = cls_name(k);
    if (nm && is_exact(nm)) dump_class(k);
}

static void pass_list(void* k, int pass) {
    const char* nm = cls_name(k);
    if (!nm) return;
    int hit = 0;
    if (pass == 0) hit = descends(k, "EnemyBase");
    else if (pass == 1) hit = descends(k, "BossBase");
    else hit = ends_with(nm, "AI") || (has_ci(nm, "boss") && !has_ci(nm, "music") && !has_ci(nm, "animation"));
    if (!hit) return;
    void* p = cls_parent(k);
    char one[160];
    snprintf(one, sizeof one, "%s<%s", nm, p ? cls_name(p) : "-");
    emit(one);
}

static void pass_hits(void* k, int pass) {
    (void)pass;
    const char* nm = cls_name(k);
    if (!nm) return;
    int rel = strcmp(nm, "EnemyBase") == 0 || strcmp(nm, "BossBase") == 0 || descends(k, "EnemyBase") ||
              descends(k, "BossBase");
    if (!rel) return;
    char one[220];
    void* it = NULL;
    void* f;
    while ((f = cls_fields(k, &it))) {
        const char* n = fld_name(f);
        if (n && has_any(n, HIT_WORDS)) {
            void* t = fld_type ? fld_type(f) : NULL;
            snprintf(one, sizeof one, "%s.%s:%s", nm, n, t && type_name ? short_type(type_name(t)) : "?");
            emit(one);
        }
    }
    it = NULL;
    void* m;
    while ((m = cls_methods(k, &it))) {
        const char* n = meth_name(m);
        if (n && has_any(n, HIT_WORDS)) {
            void* r = meth_ret ? meth_ret(m) : NULL;
            snprintf(one, sizeof one, "%s.%s/%d>%s", nm, n, meth_argc ? meth_argc(m) : -1,
                     r && type_name ? short_type(type_name(r)) : "?");
            emit(one);
        }
    }
}

__attribute__((visibility("default")))
void bearite_mod_init(const BeariteApi* api, const char* mod_id) {
    A = api;
    ID = mod_id;
    api->log(mod_id, "SCOUT loaded");
    if (!api->get_bool(mod_id, "enabled", 1)) return;
    if (!bearite_il2cpp_init(api)) {
        api->log(mod_id, "SCOUT IL2CPP not ready");
        return;
    }
    img_count = (fn_count)api->il2cpp_symbol("il2cpp_image_get_class_count");
    img_class = (fn_getcls)api->il2cpp_symbol("il2cpp_image_get_class");
    img_name = (fn_name)api->il2cpp_symbol("il2cpp_image_get_name");
    cls_name = (fn_name)api->il2cpp_symbol("il2cpp_class_get_name");
    cls_ns = (fn_name)api->il2cpp_symbol("il2cpp_class_get_namespace");
    cls_parent = (fn_ptr)api->il2cpp_symbol("il2cpp_class_get_parent");
    cls_methods = (fn_iter)api->il2cpp_symbol("il2cpp_class_get_methods");
    cls_fields = (fn_iter)api->il2cpp_symbol("il2cpp_class_get_fields");
    meth_name = (fn_name)api->il2cpp_symbol("il2cpp_method_get_name");
    fld_name = (fn_name)api->il2cpp_symbol("il2cpp_field_get_name");
    meth_argc = (fn_argc)api->il2cpp_symbol("il2cpp_method_get_param_count");
    fld_type = (fn_ptr)api->il2cpp_symbol("il2cpp_field_get_type");
    meth_ret = (fn_ptr)api->il2cpp_symbol("il2cpp_method_get_return_type");
    type_name = (fn_name)api->il2cpp_symbol("il2cpp_type_get_name");
    if (!img_count || !img_class || !img_name || !cls_name || !cls_ns || !cls_parent || !cls_methods ||
        !cls_fields || !meth_name || !fld_name) {
        api->log(mod_id, "SCOUT IL2CPP reflection functions missing");
        return;
    }

    api->log(mod_id, "SCOUT BEGIN v2");

    emit("SCOUT enemies (EnemyBase subclasses):");
    each_class(pass_list, 0);
    flush_line();

    emit("SCOUT bosses (BossBase subclasses):");
    each_class(pass_list, 1);
    flush_line();

    emit("SCOUT other *AI and *Boss* classes:");
    each_class(pass_list, 2);
    flush_line();

    emit("SCOUT hits in enemy/boss classes (Class.member:type):");
    each_class(pass_hits, 0);
    flush_line();

    each_class(pass_dump, 0);
    flush_line();

    api->log(mod_id, "SCOUT END v2");
}
