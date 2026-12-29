// For the tests of who reads files made elsewhere (probe/test.c, model/test.c): one small file for each odd thing a .glb may say, and what is to be read of it.
// All are of one box, 1 wide, 2 high and 3 deep, its corner at nothing and its faces outward, so that a turn, a mirror or a place that is lost shows.
#pragma once
#include "file/bytes.h"
#include "mesh/mesh.h"
#include "tree/tree.h"

/// `why`: what the refusal has to say, or NULL: it is read. Z up, as it is read here; `volume`: below nothing if its faces look inward.
typedef struct { const char *name, *why; size_t tris; float lo[3], hi[3], volume; } OddWant;
/// `by`: who wrote it, if that is said.
typedef struct { Mem *m; Bytes bin; const char *views, *acc, *by; size_t n_views, n_acc; } Odd;

static size_t odd_view(Odd *o, const void *p, size_t n, const char *more) {
    o->views = jot_fmt(o->m, "%s%s{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu%s}", o->views, o->n_views ? "," : "", o->bin.n, n, more);
    bytes_put(o->m, &o->bin, p, n);
    while (o->bin.n % 4) PUSH(o->m, o->bin, 0);
    return o->n_views++;
}
static size_t odd_acc(Odd *o, const char *is) { o->acc = jot_fmt(o->m, "%s%s{%s}", o->acc, o->n_acc ? "," : "", is); return o->n_acc++; }
/// `views` of what lies behind its numbers, as numbers of one kind and shape.
static size_t odd_put(Odd *o, const void *p, size_t bytes, unsigned kind, const char *type, size_t count) {
    return odd_acc(o, jot_fmt(o->m, "\"bufferView\":%zu,\"componentType\":%u,\"type\":\"%s\",\"count\":%zu", odd_view(o, p, bytes, ""), kind, type, count));
}
static const uint16_t ODD_CORNERS[36] = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
static void odd_places(float at[8][3]) { for (int i = 0; i < 8; i++) { at[i][0] = i & 1 ? 1.f : 0.f; at[i][1] = i & 2 ? 2.f : 0.f; at[i][2] = i & 4 ? 3.f : 0.f; } }
/// Its places are numbers 0, its corners 1.
static void odd_box(Odd *o) {
    float at[8][3];
    odd_places(at);
    odd_put(o, at, sizeof at, 5126, "VEC3", 8);
    odd_put(o, ODD_CORNERS, sizeof ODD_CORNERS, 5123, "SCALAR", 36);
}
static Bytes odd_done(Odd *o, const char *rest) {
    Mem *m = o->m;
    const char *t = jot_fmt(m, "{\"asset\":{\"version\":\"2.0\"%s%s%s},\"accessors\":[%s],\"bufferViews\":[%s],\"buffers\":[{\"byteLength\":%zu}],%s}", o->by ? ",\"generator\":\"" : "", o->by ? o->by : "", o->by ? "\"" : "", o->acc, o->views, o->bin.n, rest);
    Bytes text = {0}, out = {0};
    bytes_put(m, &text, t, strlen(t));
    while (text.n % 4) PUSH(m, text, ' ');
    const uint32_t head[] = {0x46546C67, 2, (uint32_t)(28 + text.n + o->bin.n), (uint32_t)text.n, 0x4E4F534A}, then[] = {(uint32_t)o->bin.n, 0x004E4942};
    bytes_put(m, &out, head, sizeof head);
    bytes_put(m, &out, text.p, text.n);
    bytes_put(m, &out, then, sizeof then);
    if (o->bin.n) bytes_put(m, &out, o->bin.p, o->bin.n);
    return out;
}
/// Rows as meshoptimizer packs them, the older kind, every step whole: each byte by itself, less than it was in the row before.
static Bytes odd_rows(Mem *m, const uint8_t *p, size_t count, size_t wide_) {
    Bytes b = {0};
    PUSH(m, b, 0xa0);
    for (size_t k = 0; k < wide_; k++) {
        for (size_t g = 0; g < (count + 15) / 16; g += 4) PUSH(m, b, 0xff);
        for (size_t i = 0; i < (count + 15) / 16 * 16; i++) {
            const int by = i < count ? (int8_t)(uint8_t)(p[i * wide_ + k] - (i ? p[(i - 1) * wide_ + k] : p[k])) : 0;
            PUSH(m, b, (uint8_t)(by < 0 ? -2 * by - 1 : 2 * by));
        }
    }
    for (size_t k = wide_; k < 32; k++) PUSH(m, b, 0);
    bytes_put(m, &b, p, wide_);
    return b;
}
/// Triangles, each of three corners said whole.
static Bytes odd_tris(Mem *m, const uint16_t *p, size_t count) {
    Bytes b = {0};
    int last = 0;
    PUSH(m, b, 0xe1);
    for (size_t i = 0; i < count / 3; i++) PUSH(m, b, 0xff);
    for (size_t i = 0; i < count; i++) {
        if (i % 3 == 0) PUSH(m, b, 0xff);
        const int by = p[i] - last;
        PUSH(m, b, (uint8_t)(by < 0 ? -2 * by - 1 : 2 * by));
        last = p[i];
    }
    for (int i = 0; i < 16; i++) PUSH(m, b, 0);
    return b;
}
/// The box with its places and corners packed, by one `filter` or none; `cut`: with that many bytes of its places missing.
static void odd_packed(Odd *o, const char *filter, size_t cut) {
    float at[8][3];
    uint32_t whole_[8][3];
    odd_places(at);
    for (int i = 0; i < 8; i++) for (int k = 0; k < 3; k++) whole_[i][k] = 0xfe000000u | (uint32_t)(at[i][k] * 4.f);
    const Bytes a = odd_rows(o->m, strcmp(filter, "NONE") ? (const uint8_t *)whole_ : (const uint8_t *)at, 8, 12), b = odd_tris(o->m, ODD_CORNERS, 36);
    const Bytes *both[2] = {&a, &b};
    for (int k = 0; k < 2; k++) {
        const size_t n = both[k]->n - (k ? 0 : cut), from = o->bin.n;
        o->views = jot_fmt(o->m, "%s%s{\"buffer\":0,\"byteLength\":%d,\"extensions\":{\"EXT_meshopt_compression\":{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu,\"count\":%d,\"byteStride\":%d,\"mode\":\"%s\",\"filter\":\"%s\"}}}",
            o->views, o->n_views ? "," : "", k ? 72 : 96, from, n, k ? 36 : 8, k ? 2 : 12, k ? "TRIANGLES" : "ATTRIBUTES", k ? "NONE" : filter);
        bytes_put(o->m, &o->bin, both[k]->p, n);
        while (o->bin.n % 4) PUSH(o->m, o->bin, 0);
        o->n_views++;
    }
    odd_acc(o, "\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":8");
    odd_acc(o, "\"bufferView\":1,\"componentType\":5123,\"type\":\"SCALAR\",\"count\":36");
}

#define ODD_MESH "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}]"
#define ODD_ONE "\"scene\":0,\"scenes\":[{\"nodes\":[0]}]," ODD_MESH ",\"nodes\":"
enum { ODD_MANY = 34 };
static Bytes odd_file(Mem *m, size_t which, OddWant *want) {
    Odd o = {.m = m, .views = "", .acc = ""};
    const OddWant box = {.tris = 12, .lo = {0.f, -3.f, 0.f}, .hi = {1.f, 0.f, 2.f}, .volume = 6.f};
    const char *rest = ODD_ONE "[{\"mesh\":0}]";
    OddWant w = box;
    size_t v;
    switch (which) {
    case 0: w.name = "a plain one"; odd_box(&o); break;
    case 1: case 2: {
        // Four places are others: the top, three higher. And places that are only said so.
        float at[8][3], up[4][3];
        odd_places(at);
        for (int i = 0; i < 4; i++) { memcpy(up[i], at[(i & 1) | 2 | (i & 2) << 1], 12); up[i][1] = 5.f; }
        const uint8_t top[4] = {2, 3, 6, 7}, all[8] = {0, 1, 2, 3, 4, 5, 6, 7};
        w.name = which == 1 ? "changes to some places" : "places that are all changes to nothing";
        if (which == 1) {
            w.hi[2] = 5.f; w.volume = 15.f;
            const size_t a = odd_view(&o, at, sizeof at, ""), b = odd_view(&o, top, 4, ""), c = odd_view(&o, up, sizeof up, "");
            odd_acc(&o, jot_fmt(m, "\"bufferView\":%zu,\"componentType\":5126,\"type\":\"VEC3\",\"count\":8,\"sparse\":{\"count\":4,\"indices\":{\"bufferView\":%zu,\"componentType\":5121},\"values\":{\"bufferView\":%zu}}", a, b, c));
        } else {
            const size_t b = odd_view(&o, all, 8, ""), c = odd_view(&o, at, sizeof at, "");
            odd_acc(&o, jot_fmt(m, "\"componentType\":5126,\"type\":\"VEC3\",\"count\":8,\"sparse\":{\"count\":8,\"indices\":{\"bufferView\":%zu,\"componentType\":5121},\"values\":{\"bufferView\":%zu}}", b, c));
        }
        odd_put(&o, ODD_CORNERS, sizeof ODD_CORNERS, 5123, "SCALAR", 36);
        break; }
    case 3: case 4: {
        w.name = which == 3 ? "places as whole numbers" : "places as parts of 32767";
        int16_t at[8][4];
        for (int i = 0; i < 8; i++) for (int k = 0; k < 4; k++) at[i][k] = k < 3 && i >> k & 1 ? (int16_t)(which == 3 ? (k + 1) * 1000 : 32767 * (k + 1) / 3) : 0;
        v = odd_view(&o, at, sizeof at, ",\"byteStride\":8");
        odd_acc(&o, jot_fmt(m, "\"bufferView\":%zu,\"componentType\":5122,\"type\":\"VEC3\",\"count\":8%s", v, which == 3 ? "" : ",\"normalized\":true"));
        odd_put(&o, ODD_CORNERS, sizeof ODD_CORNERS, 5123, "SCALAR", 36);
        rest = jot_fmt(m, "\"extensionsRequired\":[\"KHR_mesh_quantization\"],%s[{\"mesh\":0,\"scale\":[%s]}]", ODD_ONE, which == 3 ? "0.001,0.001,0.001" : "3,3,3");
        break; }
    case 5: case 6: case 7:
        w.name = which == 5 ? "packed by meshoptimizer" : which == 6 ? "packed by it as powers of two" : "packed by it, and cut short";
        if (which == 7) w.why = "it is cut short";
        odd_packed(&o, which == 6 ? "EXPONENTIAL" : "NONE", which == 7 ? 40 : 0);
        rest = "\"extensionsRequired\":[\"EXT_meshopt_compression\"]," ODD_ONE "[{\"mesh\":0}]";
        break;
    case 8: case 9:
        w.name = which == 8 ? "packed with Draco" : "packed with Draco, and as it is beside that";
        odd_box(&o);
        if (which == 8) { o.acc = "{\"componentType\":5126,\"type\":\"VEC3\",\"count\":8},{\"componentType\":5123,\"type\":\"SCALAR\",\"count\":36}"; w.why = "Draco"; }
        rest = "\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"extensions\":{\"KHR_draco_mesh_compression\":{\"bufferView\":0,\"attributes\":{\"POSITION\":0}}}}]}]";
        break;
    case 10: w.name = "one that needs what nobody here knows"; w.why = "it needs ACME_shapes, which is not read"; odd_box(&o); rest = "\"extensionsRequired\":[\"ACME_shapes\"]," ODD_ONE "[{\"mesh\":0}]"; break;
    case 11: w.name = "two scenes, the second the one to be seen"; odd_box(&o); rest = "\"scene\":1,\"scenes\":[{\"nodes\":[1]},{\"nodes\":[0]}]," ODD_MESH ",\"nodes\":[{\"mesh\":0},{\"mesh\":0,\"scale\":[9,9,9]}]"; break;
    case 12: w.name = "a node that is hidden, with one below it"; odd_box(&o);
        rest = "\"scene\":0,\"scenes\":[{\"nodes\":[0,1]}]," ODD_MESH ",\"nodes\":[{\"mesh\":0},{\"mesh\":0,\"scale\":[9,9,9],\"children\":[2],\"extensions\":{\"KHR_node_visibility\":{\"visible\":false}}},{\"mesh\":0}]"; break;
    case 13: w.name = "mirrored by its node"; odd_box(&o); rest = ODD_ONE "[{\"mesh\":0,\"scale\":[-1,1,1]}]"; w.lo[0] = -1.f; w.hi[0] = 0.f; break;
    case 14: w.name = "mirrored three ways, below one mirrored once"; odd_box(&o); rest = ODD_ONE "[{\"children\":[1],\"scale\":[1,1,-1]},{\"mesh\":0,\"scale\":[-1,-1,-1]}]";
        w.lo[0] = -1.f; w.hi[0] = 0.f; w.lo[2] = -2.f; w.hi[2] = 0.f; break;
    case 15: w.name = "a matrix that leans"; odd_box(&o); rest = ODD_ONE "[{\"mesh\":0,\"matrix\":[1,0,0,0,0.5,1,0,0,0,0,1,0,0,0,0,1]}]"; w.hi[0] = 2.f; break;
    case 16: w.name = "turned below one that is stretched"; odd_box(&o); rest = ODD_ONE "[{\"scale\":[2,1,1],\"children\":[1]},{\"mesh\":0,\"rotation\":[0,0.70710678,0,0.70710678]}]";
        w.lo[1] = 0.f; w.hi[1] = 1.f; w.hi[0] = 6.f; w.volume = 12.f; break;
    case 17: {
        w.name = "three copies of one";
        const float by[3][3] = {{0.f, 0.f, 0.f}, {10.f, 0.f, 0.f}, {20.f, 0.f, 0.f}}, size[3][3] = {{1.f, 1.f, 1.f}, {2.f, 2.f, 2.f}, {1.f, 1.f, 1.f}};
        odd_box(&o);
        odd_put(&o, by, sizeof by, 5126, "VEC3", 3);
        odd_put(&o, size, sizeof size, 5126, "VEC3", 3);
        rest = "\"extensionsRequired\":[\"EXT_mesh_gpu_instancing\"]," ODD_ONE "[{\"mesh\":0,\"extensions\":{\"EXT_mesh_gpu_instancing\":{\"attributes\":{\"TRANSLATION\":2,\"SCALE\":3}}}}]";
        w.tris = 36; w.lo[1] = -6.f; w.hi[2] = 4.f; w.hi[0] = 21.f; w.volume = 60.f;
        break; }
    case 18: w.name = "three million copies, none of them said"; w.why = "copies"; odd_box(&o); odd_acc(&o, "\"componentType\":5126,\"type\":\"VEC3\",\"count\":3000000");
        rest = ODD_ONE "[{\"mesh\":0,\"extensions\":{\"EXT_mesh_gpu_instancing\":{\"attributes\":{\"TRANSLATION\":2}}}}]"; break;
    case 19: {
        w.name = "a strip";
        // A box in one strip of fourteen.
        static const uint8_t ROUND[14] = {7, 6, 5, 4, 0, 6, 2, 7, 3, 5, 1, 0, 3, 2};
        odd_box(&o);
        odd_put(&o, ROUND, sizeof ROUND, 5121, "SCALAR", 14);
        rest = "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":2,\"mode\":5}]}]";
        break; }
    case 20: {
        w.name = "a fan";
        static const uint8_t TOP[4] = {2, 6, 7, 3};
        odd_box(&o);
        odd_put(&o, TOP, sizeof TOP, 5121, "SCALAR", 4);
        rest = "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":2,\"mode\":6}]}]";
        w.tris = 2; w.lo[2] = 2.f; w.volume = 2.f;
        break; }
    case 21: case 22: {
        w.name = which == 21 ? "a shape that is on from the start" : "a shape its node turns on, and a clip that turns it off";
        float up[8][3] = {{0}};
        const float t[2] = {0.f, 1.f}, off[2] = {1.f, 0.f};
        for (int i = 0; i < 8; i++) if (i & 2) up[i][1] = 3.f;
        odd_box(&o);
        odd_put(&o, up, sizeof up, 5126, "VEC3", 8);
        odd_put(&o, t, sizeof t, 5126, "SCALAR", 2);
        odd_put(&o, off, sizeof off, 5126, "SCALAR", 2);
        rest = jot_fmt(m, "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0%s}],\"meshes\":[{\"weights\":[%d],\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"targets\":[{\"POSITION\":2}]}]}]%s", which == 22 ? ",\"weights\":[1]" : "", which == 21,
            which == 22 ? ",\"animations\":[{\"channels\":[{\"sampler\":0,\"target\":{\"node\":0,\"path\":\"weights\"}}],\"samplers\":[{\"input\":3,\"output\":4}]}]" : "");
        w.hi[2] = 5.f; w.volume = 15.f;
        break; }
    case 23: {
        w.name = "on a bone that is not where it was bound";
        uint8_t on[8][4] = {{0}};
        float all[8][4] = {{0}}, back[16] = {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f};
        for (int i = 0; i < 8; i++) all[i][0] = 1.f;
        odd_box(&o);
        odd_put(&o, on, sizeof on, 5121, "VEC4", 8);
        odd_put(&o, all, sizeof all, 5126, "VEC4", 8);
        odd_put(&o, back, sizeof back, 5126, "MAT4", 1);
        // Where its own node stands says nothing of what hangs on bones.
        rest = "\"scenes\":[{\"nodes\":[0,1]}],\"nodes\":[{\"mesh\":0,\"skin\":0,\"translation\":[100,0,0]},{\"name\":\"bone\",\"translation\":[10,0,0]}],\"skins\":[{\"joints\":[1],\"inverseBindMatrices\":4}],"
               "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":2,\"WEIGHTS_0\":3},\"indices\":1}]}]";
        w.lo[0] = 10.f; w.hi[0] = 11.f;
        break; }
    case 24: w.name = "two meshes, each where its nodes put it"; odd_box(&o);
        rest = "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"children\":[1,2],\"translation\":[0,1,0]},{\"mesh\":0},{\"mesh\":1,\"translation\":[4,0,0],\"scale\":[1,1,2]}],"
               "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]},{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}]";
        w.tris = 24; w.lo[1] = -6.f; w.hi[0] = 5.f; w.lo[2] = 1.f; w.hi[2] = 3.f; w.volume = 18.f; break;
    case 25: w.name = "no scene at all"; odd_box(&o); rest = ODD_MESH ",\"nodes\":[{\"children\":[1]},{\"mesh\":0}]"; break;
    case 26: {
        w.name = "no corners, only places";
        float at[8][3], all[36][3];
        odd_places(at);
        for (int i = 0; i < 36; i++) memcpy(all[i], at[ODD_CORNERS[i]], 12);
        odd_put(&o, all, sizeof all, 5126, "VEC3", 36);
        rest = "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}]";
        break; }
    case 27: w.name = "with points and lines beside it"; odd_box(&o); odd_put(&o, "\7\6", 2, 5121, "SCALAR", 2);
        rest = "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1},{\"attributes\":{\"POSITION\":0},\"indices\":2,\"mode\":1},{\"attributes\":{\"POSITION\":0},\"mode\":0}]}]"; break;
    case 28: w.name = "corners that name no place"; w.why = "corner"; odd_box(&o); { static const uint16_t FAR[3] = {0, 1, 8}; odd_put(&o, FAR, sizeof FAR, 5123, "SCALAR", 3); }
        rest = "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":2}]}]"; break;
    case 29: w.name = "a node that is its own child"; w.why = "node"; odd_box(&o); rest = ODD_ONE "[{\"mesh\":0,\"children\":[1]},{\"children\":[0]}]"; break;
    case 30: w.name = "changes to places that are not there"; w.why = ""; { float at[8][3]; const uint8_t far = 9; odd_places(at); const size_t a = odd_view(&o, at, sizeof at, ""), b = odd_view(&o, &far, 1, ""), c = odd_view(&o, at, 12, "");
        odd_acc(&o, jot_fmt(m, "\"bufferView\":%zu,\"componentType\":5126,\"type\":\"VEC3\",\"count\":8,\"sparse\":{\"count\":1,\"indices\":{\"bufferView\":%zu,\"componentType\":5121},\"values\":{\"bufferView\":%zu}}", a, b, c)); odd_put(&o, ODD_CORNERS, sizeof ODD_CORNERS, 5123, "SCALAR", 36); } break;
    case 31: {
        w.name = "nine thousand nodes with one mesh of many surfaces"; w.why = "two million";
        odd_box(&o);
        Bytes all = {0}, top = {0}, on = {0};
        for (int i = 0; i < 9000; i++) { bytes_put(m, &all, i ? ",{\"mesh\":0}" : "{\"mesh\":0}", i ? 11 : 10); const char *k = jot_fmt(m, i ? ",%d" : "%d", i); bytes_put(m, &top, k, strlen(k)); }
        for (int i = 0; i < 20; i++) { static const char ONE[] = ",{\"attributes\":{\"POSITION\":0},\"indices\":1}"; bytes_put(m, &on, ONE + !i, sizeof ONE - 1 - !i); }
        rest = jot_fmt(m, "\"scenes\":[{\"nodes\":[%.*s]}],\"meshes\":[{\"primitives\":[%.*s]}],\"nodes\":[%.*s]", (int)top.n, (const char *)top.p, (int)on.n, (const char *)on.p, (int)all.n, (const char *)all.p);
        break; }
    case 32: w.name = "places packed twice as far apart as they are wide"; {
        float at[8][3], two[8][6] = {{0}};
        odd_places(at);
        for (int i = 0; i < 8; i++) memcpy(two[i], at[i], 12);
        v = odd_view(&o, two, sizeof two, ",\"byteStride\":24");
        odd_acc(&o, jot_fmt(m, "\"bufferView\":%zu,\"componentType\":5126,\"type\":\"VEC3\",\"count\":8", v));
        odd_put(&o, ODD_CORNERS, sizeof ODD_CORNERS, 5123, "SCALAR", 36);
        break; }
    default: w.name = "a million numbers that it does not have"; w.why = ""; odd_box(&o); o.acc = jot_fmt(m, "{\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":1000000},{\"bufferView\":1,\"componentType\":5123,\"type\":\"SCALAR\",\"count\":36}"); break;
    }
    *want = w;
    return odd_done(&o, rest);
}
/// What was read, in the same words.
static OddWant odd_seen(const V3 *at, const Tri *t, size_t n) {
    OddWant s = {.tris = n, .lo = {1e9f, 1e9f, 1e9f}, .hi = {-1e9f, -1e9f, -1e9f}};
    double v = 0;
    for (size_t i = 0; i < n; i++) {
        for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) { const float x = at[t[i].v[k]].c[j]; s.lo[j] = leastf(s.lo[j], x); s.hi[j] = mostf(s.hi[j], x); }
        v += (double)dot(at[t[i].v[0]], cross(at[t[i].v[1]], at[t[i].v[2]])) / 6;
    }
    s.volume = (float)v;
    return s;
}
static bool odd_same(const OddWant *a, const OddWant *b) {
    bool same = a->tris == b->tris && fabsf(a->volume - b->volume) < 2e-3f;
    for (int k = 0; k < 3; k++) same &= fabsf(a->lo[k] - b->lo[k]) < 1e-3f && fabsf(a->hi[k] - b->hi[k]) < 1e-3f;
    return same;
}
static const char *odd_said(Mem *m, const OddWant *w) {
    return jot_fmt(m, "%zu triangles, %.4g to %.4g, %.4g to %.4g, %.4g to %.4g, %.4g in all", w->tris, (double)w->lo[0] + 0., (double)w->hi[0] + 0., (double)w->lo[1] + 0., (double)w->hi[1] + 0., (double)w->lo[2] + 0., (double)w->hi[2] + 0., (double)w->volume + 0.);
}
