#include "physics/physics.h"
#include "star/letters.h"

const PhStuff phys_UNKNOWN = {"unknown", 900., 0.5, 0.15, 0.02, 0.003};       // about as heavy as hard wood
const PhStuff phys_STUFFS[PHYS_STUFFS] = {
    {"steel", 7850., 0.5, 0.25, 0.006, 0.0015}, {"iron", 7300., 0.55, 0.2, 0.008, 0.002}, {"gold", 19300., 0.45, 0.12, 0.01, 0.0005}, {"silver", 10490., 0.45, 0.15, 0.01, 0.0008},
    {"brass", 8500., 0.42, 0.25, 0.007, 0.001}, {"bronze", 8800., 0.42, 0.25, 0.007, 0.0015}, {"copper", 8960., 0.45, 0.18, 0.008, 0.001}, {"lead", 11340., 0.55, 0.04, 0.03, 0.002},
    {"aluminium", 2700., 0.45, 0.25, 0.008, 0.0015}, {"tin", 7290., 0.45, 0.15, 0.01, 0.0006}, {"stone", 2600., 0.65, 0.12, 0.012, 0.02}, {"brick", 1900., 0.7, 0.08, 0.02, 0.02},
    {"wood", 680., 0.5, 0.22, 0.015, 0.01}, {"glass", 2500., 0.35, 0.15, 0.006, 0.003}, {"crystal", 2650., 0.4, 0.15, 0.008, 0.003}, {"clay", 1900., 0.55, 0.1, 0.012, 0.005},
    {"bone", 1500., 0.5, 0.18, 0.03, 0.004}, {"cloth", 350., 0.6, 0., 0.15, 0.001}, {"leather", 900., 0.6, 0.08, 0.06, 0.002}, {"rope", 600., 0.65, 0.02, 0.12, 0.008},
    {"paper", 750., 0.4, 0.05, 0.05, 0.0002}, {"straw", 120., 0.6, 0.03, 0.2, 0.003}, {"rubber", 1150., 0.9, 0.7, 0.02, 0.003}, {"plastic", 1050., 0.38, 0.4, 0.01, 0.002},
    {"foam", 60., 0.6, 0.2, 0.08, 0.01}, {"flesh", 1010., 0.6, 0.04, 0.12, 0.01}, {"hair", 400., 0.5, 0., 0.2, 0.001}, {"fruit", 850., 0.5, 0.15, 0.03, 0.002},
    {"bread", 350., 0.6, 0.08, 0.08, 0.005}, {"wax", 920., 0.45, 0.1, 0.02, 0.003}, {"earth", 1600., 0.75, 0.02, 0.1, 0.05}, {"ice", 917., 0.06, 0.1, 0.005, 0.01},
    {"snow", 350., 0.4, 0., 0.15, 0.03}, {"coal", 1350., 0.6, 0.08, 0.05, 0.005}, {"leaf", 500., 0.5, 0., 0.2, 0.0003},
};
/// Words that mean one of them, the surer first; the first is the stuff.
static const char *const WORDS[][20] = {
    {"gold", "gold", "gilt", "gild"}, {"silver", "silver", "platin"}, {"brass", "brass"}, {"bronze", "bronze"}, {"copper", "copper"}, {"iron", "iron", "rust"},
    {"lead", "pewter"}, {"aluminium", "alumin"}, {"tin", "tinplate"}, {"steel", "steel", "metal", "chrome", "blade", "armor", "armour", "mail", "chain"},
    {"rubber", "rubber", "tyre", "tire"}, {"foam", "foam", "sponge", "cushion", "pillow", "mattress"}, {"plastic", "plastic", "vinyl", "nylon", "acrylic"},
    {"brick", "brick"}, {"clay", "clay", "ceramic", "porcelain", "terracotta", "pottery", "earthenware"}, {"glass", "glass", "bottle", "window"},
    {"crystal", "crystal", "gem", "ruby", "emerald", "sapphire", "diamond", "amethyst", "quartz", "jewel", "pearl"}, {"stone", "stone", "rock", "granite", "marble", "slate", "concrete", "plaster", "basalt", "obsidian", "rubble", "cement"},
    {"bone", "bone", "skull", "ivory", "horn", "antler", "tooth", "teeth", "skeleton"}, {"leather", "leather", "hide", "strap", "belt"}, {"rope", "rope", "cord", "twine", "string"},
    {"paper", "paper", "book", "page", "parchment", "card", "scroll"}, {"straw", "straw", "hay", "thatch", "wicker"}, {"wood", "wood", "oak", "pine", "walnut", "mahogany", "plank", "timber", "bark", "birch", "ebony", "log"},
    {"cloth", "cloth", "fabric", "linen", "velvet", "silk", "wool", "cotton", "felt", "canvas", "carpet", "curtain", "veil", "robe", "satin", "burlap"}, {"hair", "hair", "fur", "mane", "feather"},
    {"flesh", "flesh", "skin", "meat", "fish", "body"}, {"fruit", "fruit", "apple", "orange", "pumpkin", "melon", "potato", "vegetable"}, {"bread", "bread", "cheese", "cake"}, {"wax", "wax", "candle", "soap"},
    {"ice", "ice"}, {"snow", "snow"}, {"coal", "coal", "ember", "ash"}, {"leaf", "leaf", "leaves", "grass", "petal", "flower"}, {"earth", "earth", "soil", "dirt", "mud", "sand", "gravel", "clod"},
};

const PhStuff *phys_stuff_named(const char *name) {
    for (size_t i = 0; i < PHYS_STUFFS; i++) if (!strcmp(phys_STUFFS[i].name, name)) return &phys_STUFFS[i];
    return NULL;
}
static bool among(uint32_t c, const uint32_t (*in)[2], size_t n) {
    size_t lo = 0, hi = n;
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (c > in[mid][1]) lo = mid + 1; else hi = mid; }
    return lo < n && c >= in[lo][0];
}
#define AMONG(c, T) among(c, T, sizeof T / sizeof *T)
/// The next letter of UTF-8; what is none is one byte.
static uint32_t letter(const uint8_t **p) {
    uint32_t c = *(*p)++; int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (!more) return c;
    c &= 0x3Fu >> more;
    for (; more && (**p & 0xC0) == 0x80; more--) c = c << 6 | (*(*p)++ & 0x3Fu);
    return c;
}
const PhStuff *phys_stuff_of(Mem *m, const char *name) {
    // In small letters, words parted by a 0: a letter none of the words has is as good as any other (only the Kelvin sign becomes a k of ours).
    size_t cap = 0, cap2 = 0, n = 0, w = 0, long_ = strlen(name);
    char *low = mem_grow(m, NULL, &cap, long_ + 1, 1), *whole_ = mem_grow(m, NULL, &cap2, long_ * 2 + 2, 1);
    uint32_t last = ' ';
    for (const uint8_t *p = (const uint8_t *)name; *p;) {
        uint32_t c = letter(&p);
        bool alpha = c < 0x80 ? (c | 32) >= 'a' && (c | 32) <= 'z' : AMONG(c, ALPHA), upper = c < 0x80 ? c >= 'A' && c <= 'Z' : AMONG(c, UPPER);
        bool after = last < 0x80 ? last >= 'a' && last <= 'z' : AMONG(last, LOWER);
        char s = c == 0x212A ? 'k' : c >= 0x80 ? '\x7f' : c >= 'A' && c <= 'Z' ? (char)(c + 32) : (char)c;
        low[n++] = s;
        if (!alpha || (upper && after)) whole_[w++] = 0;
        if (alpha) whole_[w++] = s;
        last = c;
    }
    low[n] = whole_[w] = 0;
    const PhStuff *one = phys_stuff_named(low);
    if (one) return one;
    for (size_t i = 0; i <= w; i += strlen(whole_ + i) + 1) if (!strcmp(whole_ + i, "lead")) return phys_stuff_named("lead");
    for (size_t r = 0; r < sizeof WORDS / sizeof *WORDS; r++) for (size_t k = 1; k < 20 && WORDS[r][k]; k++) {
        const char *is = WORDS[r][k]; size_t l = strlen(is);
        // Short words only whole: "ice" is not in "device", nor "ash" in "washer".
        if (l > 4) { if (strstr(low, is)) return phys_stuff_named(WORDS[r][0]); continue; }
        for (size_t i = 0; i <= w; i += strlen(whole_ + i) + 1) {
            const char *x = whole_ + i;
            if (!strncmp(x, is, l) && (l == 4 || !x[l] || !strcmp(x + l, "s"))) return phys_stuff_named(WORDS[r][0]);
        }
    }
    return NULL;
}
