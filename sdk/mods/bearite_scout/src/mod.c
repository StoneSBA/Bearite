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
typedef void* (*fn_parent)(void*);

static const BeariteApi* A;
static const char* ID;
static int lines_left = 900;
static char buf[380];
static size_t blen = 0;

static fn_count img_count;
static fn_getcls img_class;
static fn_name cls_name, cls_ns, img_name, meth_name, fld_name;
static fn_iter cls_methods, cls_fields;
static fn_argc meth_argc;
static fn_parent cls_parent;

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
        buf[blen++] = ',';
        buf[blen++] = ' ';
    }
    memcpy(buf + blen, s, n);
    blen += n;
    buf[blen] = 0;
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

static int has_any(const char* s, const char* const* words) {
    for (int i = 0; words[i]; ++i)
        if (has_ci(s, words[i])) return 1;
    return 0;
}

static const char* const CLASS_WORDS[] = {"enemy", "boss", "monster", "hostile", "chase", "sight", "vision", "bee", "wasp", "guard", NULL};
static const char* const MEMBER_WORDS[] = {"speed", "sight", "vision", "detect", "aggro", "health", "damage", "lives", "viewdist", NULL};
static const char* const EXACT_CLASSES[] = {"PlayerBearController", "PlayerControllerBase", NULL};

static int is_exact(const char* n) {
    for (int i = 0; EXACT_CLASSES[i]; ++i)
        if (strcmp(n, EXACT_CLASSES[i]) == 0) return 1;
    return 0;
}

static void dump_class(void* k) {
    char head[300];
    const char* ns = cls_ns(k);
    const char* nm = cls_name(k);
    void* p = cls_parent ? cls_parent(k) : NULL;
    snprintf(head, sizeof head, "CLASS %s%s%s : %s", ns && *ns ? ns : "", ns && *ns ? "." : "", nm,
             p ? cls_name(p) : "-");
    flush_line();
    emit(head);
    flush_line();

    void* it = NULL;
    void* f;
    emit("fields:");
    while ((f = cls_fields(k, &it))) emit(fld_name(f));
    flush_line();

    it = NULL;
    void* m;
    emit("methods:");
    while ((m = cls_methods(k, &it))) {
        char one[160];
        snprintf(one, sizeof one, "%s/%d", meth_name(m), meth_argc ? meth_argc(m) : -1);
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

static void pass_classes(void* k, int pass) {
    (void)pass;
    const char* nm = cls_name(k);
    if (!nm) return;
    if (is_exact(nm) || has_any(nm, CLASS_WORDS)) dump_class(k);
}

static void pass_members(void* k, int pass) {
    (void)pass;
    const char* nm = cls_name(k);
    if (!nm) return;
    void* it = NULL;
    void* f;
    while ((f = cls_fields(k, &it))) {
        const char* fn = fld_name(f);
        if (fn && has_any(fn, MEMBER_WORDS)) {
            char one[200];
            snprintf(one, sizeof one, "%s.%s", nm, fn);
            emit(one);
        }
    }
    it = NULL;
    void* m;
    while ((m = cls_methods(k, &it))) {
        const char* mn = meth_name(m);
        if (mn && has_any(mn, MEMBER_WORDS)) {
            char one[200];
            snprintf(one, sizeof one, "%s.%s()/%d", nm, mn, meth_argc ? meth_argc(m) : -1);
            emit(one);
        }
    }
}

__attribute__((visibility("default")))
void bearite_mod_init(const BeariteApi* api, const char* mod_id) {
    A = api;
    ID = mod_id;
    if (!api->get_bool(mod_id, "enabled", 1)) return;
    if (!bearite_il2cpp_init(api)) {
        api->log(mod_id, "IL2CPP not ready");
        return;
    }
    img_count = (fn_count)api->il2cpp_symbol("il2cpp_image_get_class_count");
    img_class = (fn_getcls)api->il2cpp_symbol("il2cpp_image_get_class");
    img_name = (fn_name)api->il2cpp_symbol("il2cpp_image_get_name");
    cls_name = (fn_name)api->il2cpp_symbol("il2cpp_class_get_name");
    cls_ns = (fn_name)api->il2cpp_symbol("il2cpp_class_get_namespace");
    cls_parent = (fn_parent)api->il2cpp_symbol("il2cpp_class_get_parent");
    cls_methods = (fn_iter)api->il2cpp_symbol("il2cpp_class_get_methods");
    cls_fields = (fn_iter)api->il2cpp_symbol("il2cpp_class_get_fields");
    meth_name = (fn_name)api->il2cpp_symbol("il2cpp_method_get_name");
    fld_name = (fn_name)api->il2cpp_symbol("il2cpp_field_get_name");
    meth_argc = (fn_argc)api->il2cpp_symbol("il2cpp_method_get_param_count");
    if (!img_count || !img_class || !img_name || !cls_name || !cls_ns || !cls_methods || !cls_fields ||
        !meth_name || !fld_name) {
        api->log(mod_id, "IL2CPP reflection functions missing");
        return;
    }

    api->log(mod_id, "SCOUT begin: classes");
    each_class(pass_classes, 0);
    flush_line();

    api->log(mod_id, "SCOUT: members with speed/sight/vision/detect/aggro/health/damage");
    each_class(pass_members, 1);
    flush_line();

    api->log(mod_id, "SCOUT end");
}
