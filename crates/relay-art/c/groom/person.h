// Somebody to try clothes, shoes, gloves and hair on, for a test.c alone: a person made whole in a figure, with no Rust round it; and dice.
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include "human/head.h"

static uint64_t sum = 14695981039346656037u;
static inline void told(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
#define TOLD(list) told((list).p, (list).n * sizeof *(list).p)
static uint32_t dice = 7;
static inline uint32_t die(uint32_t n) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) % n; }
static inline float chance(void) { return (float)die(10000) / 10000.f; }
/// Three at once, one after another: in what order a call's words are worked out is the compiler's.
static inline V3 chances(void) { V3 v; for (int k = 0; k < 3; k++) v.c[k] = chance(); return v; }
static inline _Noreturn void bad(const char *what) { puts(what); exit(1); }
static inline Text text_of(const char *s) { return (Text){s, strlen(s)}; }
static inline uint32_t slot_of(void *of, const char *mat) { (void)of; return !strcmp(mat, "Skin") ? 0 : !strcmp(mat, "Head") ? 1 : !strcmp(mat, "Eye") ? 2 : 3; }
/// A person of a kind; NULL and why where none can be made so.
static inline Figure *person(Mem *m, const HeadLore *l, const HumanRecipe *h, unsigned threads, const char **why) {
    Human o;
    if (!whole_make(m, l, h, (HumanMores){0}, threads, &o, why)) return NULL;
    size_t cap = 0;
    Figure *f = mem_grow(m, NULL, &cap, 1, sizeof *f);
    f->name = h->kind;
    SkelBones b;
    if (!human_bones(m, h, &b, why) || !skel_hang(m, b, (NearAsk){0}, &f->joints, why)) return NULL;
    static const char *const MATS[4] = {"Skin", "Head", "Eye", "Hair"};
    for (int i = 0; i < 4; i++) PUSH(m, f->mats, MATS[i]);
    WholeBody w;
    if (!whole_body(m, &o, f, (SlotAsk){NULL, slot_of}, &w, why)) return NULL;
    Ids by_face = {0}, by_point = {0};
    for (size_t i = 0; i < w.meshes.n; i++) {
        const Mesh *x = &AT(w.meshes, i);
        mesh_add(m, &f->mesh, x);
        for (size_t t = 0; t < faces_of(x); t++) PUSH(m, by_face, (uint32_t)i);
        for (size_t v = 0; v < x->at.n; v++) PUSH(m, by_point, (uint32_t)i);
    }
    Data n = {.kind = OF_V3};
    n.v3 = (V3s){0};
    for (size_t c = 0; c < f->mesh.corners.n; c++) PUSH(m, n.v3, v3(0.f, 0.f, 1.f));
    mesh_set(m, &f->mesh, "normal", BY_CORNER, &n);
    whole_finish(m, &w, &f->mesh, by_face);
    f->morphs = whole_morphs(m, &w, &f->mesh, by_point);
    for (size_t v = 0; v < f->mesh.at.n; v++) { const Hang g = whole_held(m, &w, AT(f->mesh.at, v)); PUSH(m, f->skin, g); }
    return f;
}
static inline HumanRecipe of_kind(const char *kind, uint32_t tris) {
    HumanRecipe h;
    if (!human_of(kind, &h)) give_up("a kind there is");
    h.tris = tris;
    return h;
}
