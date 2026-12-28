// What EXT_meshopt_compression and KHR_meshopt_compression pack, as the appendices of the two extensions have it: rows of numbers (0xa0, 0xa1), triangles
// (0xe0, 0xe1), other corners (0xd0, 0xd1), and the four filters. Nothing in a packed row is trusted: each byte is asked for before it is read.
#include <math.h>
#include "base/vec.h"
#include "probe/unpack.h"

typedef struct { const uint8_t *p, *end; bool bad; } From;
static uint8_t next(From *f) { if (f->p >= f->end) { f->bad = true; return 0; } return *f->p++; }
static const uint8_t *some(From *f, size_t n) { if ((size_t)(f->end - f->p) < n) { f->bad = true; return NULL; } const uint8_t *p = f->p; f->p += n; return p; }

// ---- rows of numbers: blocks of up to 256, each byte of a row by itself, as steps from the row before
enum { BLOCK = 256, GROUP = 16 };
/// Sixteen bytes in `bits` each, all ones being one that stands whole behind them.
static void group(From *f, int bits, uint8_t *out) {
    if (!bits) { memset(out, 0, GROUP); return; }
    const uint8_t *p = some(f, (size_t)bits * GROUP / 8);
    if (!p) return;
    const unsigned all = (1u << bits) - 1;
    if (bits == 8) { memcpy(out, p, GROUP); return; }
    for (int i = 0; i < GROUP; i++) {
        const int at = i * bits;
        // Single bits lie the other way round in their byte than twos and fours.
        const unsigned x = bits == 1 ? (unsigned)p[at / 8] >> at % 8 & 1 : (unsigned)p[at / 8] >> (8 - bits - at % 8) & all;
        out[i] = x == all ? next(f) : (uint8_t)x;
    }
}
static void column(From *f, const int bits[4], size_t many, uint8_t *out) {
    const size_t groups = (many + GROUP - 1) / GROUP;
    const uint8_t *how = some(f, (groups + 3) / 4);
    for (size_t g = 0; how && g < groups && !f->bad; g++) group(f, bits[how[g / 4] >> g % 4 * 2 & 3], out + g * GROUP);
}
static const char *rows(const uint8_t *p, size_t n, size_t count, size_t wide_, uint8_t *out) {
    static const int BITS[5] = {0, 1, 2, 4, 8}, OLD[4] = {0, 2, 4, 8};
    const int version = n ? p[0] & 15 : 2;
    if (!n || p[0] >> 4 != 10 || version > 1) return "it is packed in a way that is not known";
    // At the end: the row before the first, and in the newer kind how each four bytes of a row go together.
    const size_t tail = wide_ + (version ? wide_ / 4 : 0), kept = version ? (tail > 24 ? tail : 24) : tail > 32 ? tail : 32;
    if (n - 1 < kept) return "it is cut short";
    const uint8_t *channel = p + n - (version ? wide_ / 4 : 0);
    uint8_t last[256], by[4][BLOCK];
    memcpy(last, p + n - tail, wide_);
    From f = {p + 1, p + n - kept, false};
    size_t block = 8192 / wide_ & ~(size_t)(GROUP - 1);
    if (block > BLOCK) block = BLOCK;
    for (size_t at = 0; at < count; at += block) {
        const size_t many = count - at < block ? count - at : block;
        const uint8_t *how = version ? some(&f, wide_ / 4) : NULL;
        for (size_t k = 0; k < wide_ && !f.bad; k += 4) {
            for (int j = 0; j < 4; j++) {
                const int is = how ? how[k / 4] >> j * 2 & 3 : 0;
                const uint8_t *whole_ = is == 3 ? some(&f, many) : NULL;
                if (whole_) memcpy(by[j], whole_, many);
                else if (is >= 2) memset(by[j], 0, many);
                else column(&f, version ? BITS + is : OLD, many, by[j]);
            }
            if (f.bad) break;
            const uint8_t c = version ? channel[k / 4] : 0;
            uint8_t *to = out + at * wide_ + k;
            if ((c & 3) == 3) return "it is packed in a way that is not known";
            if ((c & 3) == 0) for (int j = 0; j < 4; j++) {
                uint8_t was = last[k + (size_t)j];
                for (size_t i = 0; i < many; i++) { const uint8_t x = by[j][i]; was = (uint8_t)(was + (uint8_t)(x >> 1 ^ -(x & 1))); to[i * wide_ + (size_t)j] = was; }
            } else if ((c & 3) == 1) for (int j = 0; j < 4; j += 2) {
                uint16_t was = (uint16_t)(last[k + (size_t)j] | last[k + (size_t)j + 1] << 8);
                for (size_t i = 0; i < many; i++) {
                    const uint32_t x = (uint32_t)by[j][i] | (uint32_t)by[j + 1][i] << 8;
                    was = (uint16_t)(was + (x >> 1 ^ (0u - (x & 1))));
                    to[i * wide_ + (size_t)j] = (uint8_t)was; to[i * wide_ + (size_t)j + 1] = (uint8_t)(was >> 8);
                }
            } else {
                const unsigned turn = (32u - (c >> 4)) & 31;
                uint32_t was = (uint32_t)last[k] | (uint32_t)last[k + 1] << 8 | (uint32_t)last[k + 2] << 16 | (uint32_t)last[k + 3] << 24;
                for (size_t i = 0; i < many; i++) {
                    const uint32_t x = (uint32_t)by[0][i] | (uint32_t)by[1][i] << 8 | (uint32_t)by[2][i] << 16 | (uint32_t)by[3][i] << 24;
                    was ^= x << turn | x >> ((32 - turn) & 31);
                    for (int j = 0; j < 4; j++) to[i * wide_ + (size_t)j] = (uint8_t)(was >> 8 * j);
                }
            }
        }
        if (f.bad) return "it is cut short";
        memcpy(last, out + (at + many - 1) * wide_, wide_);
    }
    return f.p == f.end ? NULL : "its packed numbers do not end where they should";
}

// ---- corners
static uint32_t number(From *f) {
    uint32_t x = 0;
    for (int i = 0; i < 5; i++) { const uint8_t b = next(f); x |= (uint32_t)(b & 127) << 7 * i; if (b < 128) break; }
    return x;
}
static uint32_t step(uint32_t x) { return x >> 1 ^ (0u - (x & 1)); }
typedef struct { uint32_t edge[16][2], point[16]; unsigned e, v; } Lately;
static void point(Lately *l, uint32_t x, bool on) { l->point[l->v] = x; l->v = (l->v + on) & 15; }
static void edge(Lately *l, uint32_t a, uint32_t b) { l->edge[l->e][0] = a; l->edge[l->e][1] = b; l->e = (l->e + 1) & 15; }
static const char *triangles(const uint8_t *p, size_t n, size_t count, uint32_t *out) {
    const int version = n ? p[0] & 15 : 2;
    if (!n || p[0] >> 4 != 14 || version > 1) return "it is packed in a way that is not known";
    if (count % 3) return "it packs corners that are no triangles";
    if (n < 17 || n - 17 < count / 3) return "it is cut short";
    const uint8_t *code = p + 1, *table = p + n - 16;
    From f = {code + count / 3, table, false};
    Lately l;
    memset(&l, 255, sizeof l);
    l.e = l.v = 0;
    uint32_t new = 0, last = 0;
    const unsigned far = version ? 13 : 15;
    for (size_t t = 0; t < count / 3; t++) {
        const uint8_t c = code[t];
        uint32_t a[3];
        if (c < 0xf0) {
            const uint32_t *e = l.edge[(l.e - 1u - (c >> 4)) & 15];
            const unsigned k = c & 15;
            bool on = true;
            a[0] = e[0]; a[1] = e[1];
            if (k < far) { a[2] = k ? l.point[(l.v - 1u - k) & 15] : new++; on = !k; }
            else last = a[2] = k == 15 ? last + step(number(&f)) : k == 13 ? last - 1 : last + 1;
            point(&l, a[2], on);
            edge(&l, a[2], a[1]);
            edge(&l, a[0], a[2]);
        } else {
            const bool known = c < 0xfe;
            const uint8_t x = known ? table[c & 15] : next(&f);
            const unsigned k[3] = {c == 0xff ? 15 : 0, x >> 4, x & 15};
            if (!known && !x) new = 0;
            // Those that are new or lay near first, then those that are said.
            for (int i = 0; i < 3; i++) a[i] = !k[i] ? new++ : l.point[(l.v - k[i]) & 15];
            for (int i = 0; i < 3 && !known; i++) if (k[i] == 15) last = a[i] = last + step(number(&f));
            for (int i = 0; i < 3; i++) point(&l, a[i], !i || !k[i] || (!known && k[i] == 15));
            edge(&l, a[1], a[0]); edge(&l, a[2], a[1]); edge(&l, a[0], a[2]);
        }
        memcpy(out + t * 3, a, sizeof a);
    }
    return f.bad ? "it is cut short" : f.p == f.end ? NULL : "its packed triangles do not end where they should";
}
static const char *corners(const uint8_t *p, size_t n, size_t count, uint32_t *out) {
    if (!n || p[0] >> 4 != 13 || (p[0] & 15) > 1) return "it is packed in a way that is not known";
    if (n < 5 || n - 5 < count) return "it is cut short";
    From f = {p + 1, p + n - 4, false};
    uint32_t last[2] = {0, 0};
    for (size_t i = 0; i < count; i++) { const uint32_t x = number(&f); out[i] = last[x & 1] += step(x >> 1); }
    return f.bad ? "it is cut short" : f.p == f.end ? NULL : "its packed corners do not end where they should";
}

// ---- filters
static int near_int(float x) { return x != x || fabsf(x) > 1e9f ? 0 : (int)(x + (x >= 0.f ? .5f : -.5f)); }
static const char *filtered(const char *how, uint8_t *p, size_t count, size_t wide_) {
    const bool small = wide_ == 4;
    if (!strcmp(how, "NONE")) return NULL;
    if (!strcmp(how, "EXPONENTIAL")) {
        for (size_t i = 0; i < count * (wide_ / 4); i++) {
            uint32_t x;
            memcpy(&x, p + i * 4, 4);
            const int32_t much = (int32_t)(x & 0xffffff) - ((x & 0x800000) ? 0x1000000 : 0), by = (int32_t)(x >> 24) - ((x >> 31) ? 256 : 0);
            const float y = ldexpf((float)much, by);
            memcpy(p + i * 4, &y, 4);
        }
        return NULL;
    }
    const bool ways = !strcmp(how, "OCTAHEDRAL"), turns = !strcmp(how, "QUATERNION"), colours = !strcmp(how, "COLOR");
    if (!ways && !turns && !colours) return "it is packed in a way that is not known";
    if (wide_ != 8 && (turns || !small)) return "its packed numbers have a width they cannot have";
    for (size_t i = 0; i < count; i++) {
        int v[4], o[4];
        for (size_t k = 0; k < 4; k++) {
            int16_t two = 0;
            if (small) v[k] = colours && k != 1 && k != 2 ? p[i * 4 + k] : (int8_t)p[i * 4 + k];
            else { memcpy(&two, p + i * 8 + k * 2, 2); v[k] = colours && k != 1 && k != 2 ? (uint16_t)two : two; }
        }
        if (ways) {
            float x = (float)v[0], y = (float)v[1], z = (float)v[2] - fabsf(x) - fabsf(y), under = z >= 0.f ? 0.f : z;
            x += x >= 0.f ? under : -under;
            y += y >= 0.f ? under : -under;
            const float by = (small ? 127.f : 32767.f) / sqrtf(x * x + y * y + z * z);
            o[0] = near_int(x * by); o[1] = near_int(y * by); o[2] = near_int(z * by); o[3] = v[3];
        } else if (turns) {
            const float s = (float)(v[3] | 3), x = (float)v[0], y = (float)v[1], z = (float)v[2], left = s * s * 2.f - x * x - y * y - z * z, by = 32767.f / sqrtf(2.f) / s;
            const int which = v[3] & 3;
            o[(which + 1) & 3] = near_int(x * by); o[(which + 2) & 3] = near_int(y * by); o[(which + 3) & 3] = near_int(z * by); o[which] = near_int(sqrtf(left >= 0.f ? left : 0.f) * by);
        } else {
            int all = v[3];
            all |= all >> 1; all |= all >> 2; all |= all >> 4; all |= all >> 8;
            const float by = all ? (small ? 255.f : 65535.f) / (float)all : 0.f;
            o[0] = near_int((float)(v[0] + v[1] - v[2]) * by); o[1] = near_int((float)(v[0] + v[2]) * by); o[2] = near_int((float)(v[0] - v[1] - v[2]) * by);
            o[3] = near_int((float)((v[3] << 1 & all) | (v[3] & 1)) * by);
        }
        for (size_t k = 0; k < 4; k++) if (small) p[i * 4 + k] = (uint8_t)o[k]; else { const uint16_t two = (uint16_t)o[k]; memcpy(p + i * 8 + k * 2, &two, 2); }
    }
    return NULL;
}

const char *probe_unpack(Mem *m, const uint8_t *p, size_t n, const char *mode, const char *filter, size_t count, size_t wide_, Bytes *out) {
    const bool numbers = !strcmp(mode, "ATTRIBUTES"), tris = !strcmp(mode, "TRIANGLES");
    if (!numbers && !tris && strcmp(mode, "INDICES")) return "it is packed in a way that is not known";
    if (numbers ? !wide_ || wide_ > 256 || wide_ % 4 : wide_ != 2 && wide_ != 4) return "its packed numbers have a width they cannot have";
    // A thousand to one is the most it can be packed; whoever says more says it of bytes that are not there.
    if (count > (numbers ? (n + 1) * 1024 / wide_ : (n + 1) * 3)) return "it is cut short";
    const size_t from = out->n;
    if (!count) return NULL;
    if (numbers) {
        uint8_t *to = bytes_more(m, out, count * wide_);
        const char *why = rows(p, n, count, wide_, to);
        return why ? why : filtered(filter, to, count, wide_);
    }
    Ids all = {0};
    SIZED(m, all, count);
    const char *why = tris ? triangles(p, n, count, all.p) : corners(p, n, count, all.p);
    if (why) return why;
    uint8_t *to = bytes_more(m, out, count * wide_);
    for (size_t i = 0; i < count; i++) { const uint32_t x = all.p[i]; if (wide_ == 2 && x > 65535) { out->n = from; return "a packed corner is larger than its kind of number"; } for (size_t k = 0; k < wide_; k++) to[i * wide_ + k] = (uint8_t)(x >> 8 * k); }
    return NULL;
}
