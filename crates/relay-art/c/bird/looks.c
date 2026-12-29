// What colours a bird has: a coat is a colour for each sort of its feathers, how those are marked, and what is bare of it.
#include "bird/looks.h"
#include "stuff/made.h"

#define PLATE(c_, mask_) COAT(.color = ONE(c_), .mask = MAYBE(mask_))
#define SHADE(c_, mask_) COAT(.color = ONE(c_), .multiply = true, .mask = MAYBE(mask_))
#define HEX(c) made_hex(c)
#define CAVITY(r_) ((RField){.is = FIELD_CAVITY, .cavity = r_})

typedef struct {
    const char *kind, *name;
    // crown nape back rump | face throat breast belly | thigh lesser covert second | prim tail under bare
    const char *c[BIRD_ZONES];
    const char *mark, *edge, *sheen;                                    // the colours of its marks, of pale edges, of its shine
    const char *how;                                                    // plume.h: marks, edges, shine
    const char *beak, *tip, *leg, *claw, *eye;                          // tip: of the beak
} BirdCoat;
#define PLAIN "................" "2222222223333322" "0000000000000000"
static const BirdCoat COATS[] = {
    {"sparrow", "sparrow", {"#6f6b67", "#6a3a1f", "#8c6642", "#87806f", "#cbc5b8", "#1c1917", "#a69c8d", "#c8c0b1", "#b3a998", "#74401f", "#7d5836", "#54432f", "#453829", "#43372b", "#b8b0a2", "#a8775a"}, "#241b14", "#c9a77c", "#ffffff",
        ".kk......iiii..." "1244111116776422" "0000000000000000", "#3a332d", "#1f1b18", "#a87a5e", "#3b2f29", "#1c1009"},
    {"sparrow", "robin", {"#6a5a3e", "#6a5a3e", "#6d5d41", "#716248", "#c4551c", "#cb5a1d", "#c65619", "#ddd8cb", "#b3a78d", "#6b5b3f", "#66563b", "#54472f", "#463b2a", "#594a34", "#b9ae9a", "#5e3a2b"}, "#3a2e20", "#a58f66", "#ffffff",
        "................" "1111111113544311" "0000000000000000", "#2f2720", "#1c1714", "#6a4434", "#2f2420", "#140c08"},
    {"sparrow", "bluetit", {"#3f78bd", "#33548a", "#728d4c", "#8ba25c", "#f0eee5", "#18203a", "#e6cb35", "#eddb66", "#e6dda2", "#4c84c4", "#3f70ae", "#4d6d8e", "#435d7c", "#3e6fab", "#d2d3b6", "#5d6a7a"}, "#1b2440", "#eef2ee", "#ffffff",
        "................" "1111111118864211" "1000000001110100", "#34363e", "#1f2026", "#5f6c7c", "#33373f", "#120c0a"},
    {"sparrow", "canary", {"#f3cc1c", "#f0c71c", "#edc21d", "#f4d23a", "#f5cf1e", "#f6d223", "#f5cd1c", "#f7dc55", "#f6e07a", "#efc41e", "#efc526", "#ecca48", "#e9ca5a", "#eccb4a", "#f5e08a", "#d9a08d"}, "#c79a10", "#fbeeb0", "#ffffff",
        PLAIN, "#e8bda6", "#dba58c", "#d8a291", "#b98a7a", "#1a0d08"},
    {"pigeon", "blue", {"#5a646f", "#476659", "#8f99a4", "#c6ccd0", "#5b6570", "#644d6d", "#6d6b7d", "#8f98a3", "#949da8", "#9ba4ae", "#a5adb6", "#8f98a2", "#616972", "#7b848e", "#ced4d8", "#b8453e"}, "#25282d", "#c4cbd0", "#4fa08a",
        "..........ttht.." "1111111112333211" "0700174000000000", "#45444a", "#2c2b2f", "#b9473f", "#332d2c", "#d4682a"},
    {"pigeon", "white", {"#efede8", "#efede8", "#efede8", "#f1efea", "#efede8", "#eeece6", "#efede8", "#f1efea", "#efede8", "#efede8", "#eeece7", "#ebe9e4", "#e9e7e2", "#ebe9e4", "#f1efea", "#c65a52"}, "#cfccc4", "#ffffff", "#ffffff",
        PLAIN, "#dcaea2", "#cf9a90", "#c9605a", "#8a6a64", "#1d110e"},
    {"crow", "black", {"#17181c", "#18191d", "#16171b", "#17181c", "#16171a", "#18191d", "#18191d", "#1a1b1e", "#19191d", "#16171c", "#15161b", "#15151a", "#151519", "#15161a", "#1c1c20", "#1a1a1d"}, "#0b0b0e", "#33343c", "#363d5c",
        "................" "1121111111222211" "1222112111333320", "#1b1b1e", "#141416", "#1d1d20", "#121214", "#1d0f08"},
    {"crow", "hooded", {"#1a1b1e", "#8e8b87", "#918e8a", "#8b8884", "#17181b", "#1a1b1e", "#94918c", "#979490", "#8f8c88", "#17181c", "#16171b", "#15161a", "#151519", "#15161a", "#7f7c79", "#1a1a1d"}, "#4b4947", "#b3b0ab", "#363d5c",
        ".kk...k........." "1111111111222211" "1000110000333320", "#1b1b1e", "#141416", "#1d1d20", "#121214", "#1d0f08"},
    {"crow", "magpie", {"#131418", "#131418", "#ecebe6", "#17181c", "#131418", "#131418", "#131418", "#efeeea", "#17171b", "#eceae5", "#1b2c55", "#17325e", "#16202e", "#143a33", "#17181c", "#1a1a1d"}, "#0b0b0e", "#dfe3e6", "#2f7f96",
        "................" "0000000000222200" "4400444000899900", "#1a1a1d", "#131315", "#1b1b1e", "#121214", "#1b0e08"},
    {"gull", "grey", {"#f0efeb", "#f0efeb", "#a4adb4", "#eeedea", "#f1f0ec", "#f2f1ee", "#f2f1ee", "#f2f1ee", "#f1f0ed", "#a5aeb5", "#a2abb3", "#a0a9b1", "#9ba4ab", "#f0efec", "#e9e9e7", "#dba79f"}, "#1a1b1d", "#f6f6f4", "#ffffff",
        "............h..." "0010000002387000" "0000000000000000", "#e4b636", "#d8572f", "#dfa9a1", "#3a3230", "#e8df9f"},
    {"gull", "black", {"#f0efeb", "#f0efeb", "#2b2d30", "#eeedea", "#f1f0ec", "#f2f1ee", "#f2f1ee", "#f2f1ee", "#f1f0ed", "#2d2f33", "#2a2c30", "#292b2f", "#202226", "#f0efec", "#dcdcda", "#dba79f"}, "#0f1012", "#f4f4f2", "#ffffff",
        "............h..." "0010000002387000" "0000000000000000", "#e4b636", "#d8572f", "#d9b0a6", "#3a3230", "#e8df9f"},
    {"parrot", "scarlet", {"#b9201a", "#b8211a", "#b3221a", "#3f86bd", "#eadfd0", "#bb231b", "#ba221b", "#b6231c", "#b1231c", "#b4231b", "#dda11d", "#2659a4", "#1f4690", "#b0211b", "#b5452a", "#3a3634"}, "#1d4f9c", "#e2b94a", "#4a7fd0",
        "..........c....." "1111111113432211" "1110011111233100", "#e8dfcc", "#c9bca4", "#403b39", "#1e1c1b", "#e9e1a6"},
    {"parrot", "blue", {"#3d8f5a", "#1f70b4", "#1e6cb0", "#2a7cc0", "#eee7dc", "#1e2c26", "#e9a51a", "#eaae24", "#e6a724", "#1f6db2", "#1c66aa", "#1c5da0", "#1a4f8c", "#1b5a9c", "#d9a233", "#3a3634"}, "#123f70", "#58a5d6", "#4aa0e0",
        "................" "1111111113322211" "2222012111333300", "#232224", "#151416", "#403b39", "#1e1c1b", "#ece6b4"},
    {"parrot", "green", {"#4d9a2c", "#4a962b", "#418a28", "#5aa535", "#c93a22", "#5ca236", "#63a83a", "#72b043", "#6aa83e", "#43902a", "#3f8729", "#377a2c", "#2c5e35", "#4c8f2e", "#a9b46a", "#8b7d74"}, "#1f4a1c", "#8fc35a", "#8fd060",
        "................" "1121011113333211" "1111001000222200", "#e3cda6", "#b9a27c", "#97897f", "#3a322d", "#d8742a"},
    {"parrot", "white", {"#f2ce4a", "#f3f1ec", "#f2f0eb", "#f3f1ed", "#f3f1ec", "#f3f1ec", "#f3f1ec", "#f4f2ee", "#f3f1ec", "#f2f0eb", "#f1efea", "#efede7", "#eeebe2", "#f0ebd8", "#f3eccc", "#3a3634"}, "#d9d6cd", "#ffffff", "#ffffff",
        PLAIN, "#2c2b2d", "#1b1a1c", "#403b39", "#1e1c1b", "#1a0f0b"},
    {"hawk", "redtail", {"#5c4029", "#6b4b31", "#4d3726", "#6d5338", "#6e5138", "#cbb898", "#dccbaf", "#dccdb2", "#cba981", "#54392a", "#4c3828", "#5b4734", "#3f3127", "#a8572b", "#d3c5ac", "#deb63c"}, "#2f2118", "#a98a63", "#ffffff",
        ".kk.kkkb.ibbbtb." "1232111134443221" "0000000000000000", "#3a3b40", "#1a1a1d", "#deb53d", "#19181a", "#8a5520"},
    {"hawk", "peregrine", {"#24282e", "#2f353c", "#515d69", "#7a8794", "#23262b", "#f0ece1", "#ece6d8", "#e6e0d2", "#e0dbd0", "#4c5762", "#4a5560", "#434d57", "#353c44", "#5d6974", "#d9d6cd", "#e2b933"}, "#20242a", "#8f9ba6", "#ffffff",
        "..bb..sbbbbbbbb." "0122000023333200" "0000000000000000", "#4d5560", "#1b1c1f", "#e2b933", "#171618", "#1f120b"},
    {"hawk", "kestrel", {"#7f8a94", "#8f959a", "#a4552b", "#8a9299", "#b9b3a5", "#e6d9bd", "#d9bc92", "#dfc7a2", "#d8b98c", "#a9582d", "#a3552d", "#4a3529", "#2e2723", "#838e98", "#e0d3bb", "#e2b933"}, "#1e1916", "#d8a981", "#ffffff",
        "k.s.k.kk.ssb.tb." "1010000011122200" "0000000000000000", "#525a63", "#1d1d20", "#e2b933", "#171618", "#1c100a"},
    {"eagle", "bald", {"#f0ede5", "#efece3", "#36271c", "#4a382a", "#f1eee6", "#f0ede4", "#35261b", "#33241a", "#33251b", "#35261b", "#33241a", "#2d2119", "#261c16", "#f0ede5", "#3a2b20", "#e3ab2b"}, "#1a120d", "#6b5139", "#ffffff",
        "..........iii..." "1143001223544120" "0000000000000000", "#e8b02c", "#d99c22", "#e4ad2e", "#17151a", "#e8d984"},
    {"eagle", "golden", {"#96672f", "#b6803d", "#47321f", "#5e452c", "#7d5530", "#523a24", "#432f1f", "#3f2c1d", "#60462c", "#5a4128", "#4c3622", "#3c2b1d", "#2a1f17", "#3b2c1f", "#54402c", "#e2b033"}, "#1e150e", "#8a6a43", "#ffffff",
        ".kk.......iibb.." "2443112223544221" "0000000000000000", "#4a4a4e", "#1d1c1f", "#e2b033", "#17151a", "#a8661e"},
    {"owl", "tawny", {"#6d4d31", "#74543a", "#6f5036", "#7d5f42", "#bda283", "#dcccb0", "#cfb793", "#d9c7a9", "#c7b08b", "#60452f", "#7a5a3c", "#7e6144", "#775b40", "#7f6144", "#d2c1a3", "#b9a580"}, "#35241a", "#d3bb93", "#ffffff",
        "kkkb..kk.sbBBBB." "2222112113642211" "0000000000000000", "#cdb972", "#b9a45e", "#b8a37f", "#2a2422", "#130b08"},
    {"owl", "barn", {"#c89a5b", "#c49558", "#bf935b", "#c9a26c", "#f6f2e9", "#f5f0e4", "#f3ecdd", "#f7f3ea", "#f5f0e5", "#c0935a", "#c59a63", "#cda672", "#cfa873", "#d2ad7a", "#f7f3ea", "#d9c3b0"}, "#6a5a4a", "#e9d6b0", "#ffffff",
        "sss...s..ssBBB.." "1111000001222100" "0000000000000000", "#e4d2c0", "#d8bfab", "#d6bfae", "#4a3d38", "#0f0a08"},
    {"owl", "snowy", {"#f3f2ee", "#f3f2ee", "#f1f0ec", "#f3f2ee", "#f5f4f1", "#f5f4f1", "#f3f2ee", "#f4f3f0", "#f4f3f0", "#f1f0ec", "#f1f0ec", "#f0efeb", "#f0efea", "#f1f0ec", "#f5f4f1", "#e9e7e2"}, "#3c3a39", "#ffffff", "#ffffff",
        "s.bb..bb.bbBBBb." "0000000000000000" "0000000000000000", "#2b2a2d", "#1a191b", "#e9e7e2", "#1c1a1c", "#eec027"},
    {"owl", "horned", {"#5e452e", "#7b5a39", "#66492f", "#7a5b3c", "#b57f49", "#e4dac6", "#b98f5f", "#c5a577", "#c2a274", "#553d2a", "#6f5236", "#705439", "#6a5038", "#745739", "#c8ac82", "#c0a477"}, "#231811", "#b99463", "#ffffff",
        "kkkb..kb.kbBBBb." "2222112113432211" "0000000000000000", "#3a3839", "#1c1a1c", "#bfa477", "#19161a", "#ea7f1c"},
    {"chicken", "red", {"#b85a1c", "#d17d25", "#7e2f15", "#d0802a", "#b8352a", "#c0591c", "#201e1d", "#1e1c1b", "#1f1d1c", "#8a3718", "#1b3a35", "#94602f", "#2b221c", "#12302b", "#3a302a", "#948f70"}, "#1a1310", "#e4a24a", "#2f8a70",
        ".kkk......i....." "2422021113232211" "0210001110700800", "#bfa468", "#a58b52", "#9a9474", "#6a624c", "#c5641f"},
    {"chicken", "brown", {"#9a5529", "#9d5a2c", "#8b4a24", "#93512a", "#b8352a", "#a3602f", "#a5622f", "#ae7040", "#a86a3b", "#8c4b25", "#874a27", "#7c4526", "#5c3622", "#54331f", "#b58557", "#d6ab4c"}, "#3d2214", "#c98f56", "#ffffff",
        ".kk........i.h.." "1332012113443211" "0000000000000000", "#cda45c", "#b98e48", "#dab050", "#a98c58", "#c5641f"},
    {"chicken", "white", {"#f3f0e8", "#f3f0e7", "#f2efe7", "#f3f0e8", "#c23a30", "#f3f0e8", "#f4f1e9", "#f4f1ea", "#f3f0e8", "#f2efe7", "#f1eee6", "#efece3", "#ede9df", "#efece3", "#f4f1ea", "#e4b93f"}, "#d6d1c4", "#ffffff", "#ffffff",
        PLAIN, "#e4bb58", "#d8ab43", "#e6bb42", "#c9a75a", "#c96a22"},
    {"chicken", "barred", {"#c9c7c1", "#c9c7c1", "#c4c2bc", "#c6c4be", "#bd382d", "#c9c7c1", "#c7c5bf", "#cbc9c3", "#c8c6c0", "#c3c1bb", "#c3c1bb", "#c1bfb9", "#bebcb6", "#c0beb8", "#cfcdc7", "#e0bb52"}, "#2e2f33", "#d8d6d0", "#ffffff",
        "bbbb.bbbbbbbbbb." "0000000000000000" "0000000000000000", "#d3b05c", "#bd9848", "#e0bb52", "#b39c62", "#c5641f"},
    {"duck", "mallard", {"#12432f", "#10402e", "#7d746a", "#1c1f1e", "#124531", "#15442f", "#51291a", "#bab6ad", "#aea99f", "#80796f", "#877d72", "#2b3f92", "#5b544c", "#dad6ce", "#ece9e2", "#e2762b"}, "#3b342d", "#e9e6df", "#2fa070",
        ".oi..o....i....." "0010001112394310" "8900880000090000", "#c9b445", "#b39c34", "#e2762b", "#3a2a20", "#1f120b"},
    {"duck", "hen", {"#6b5236", "#8a6d49", "#6f5638", "#7a6040", "#a98c63", "#c3a982", "#96764e", "#a88b62", "#a38659", "#745a3b", "#745b3d", "#34498f", "#5f4e3a", "#8f7650", "#e4ddcf", "#dd7c38"}, "#3a2a1b", "#c9a878", "#4d6cd0",
        "kkiikkiiiii..i.." "2144112244595310" "0000000000070000", "#b57a3c", "#7d5a34", "#dd7c38", "#3a2a20", "#1f120b"},
    {"duck", "white", {"#f4f1e8", "#f4f1e8", "#f3f0e7", "#f3f0e7", "#f4f1e8", "#f4f1e8", "#f3f0e7", "#f4f1e9", "#f4f1e8", "#f3f0e7", "#f2efe6", "#f0ede3", "#eeebe0", "#f0ede3", "#f4f1e9", "#e8872c"}, "#d9d4c6", "#ffffff", "#ffffff",
        PLAIN, "#eaa034", "#e39428", "#ea8a2e", "#c98a55", "#2b4a7a"},
    {"goose", "grey", {"#857a6c", "#8a7f71", "#766b5e", "#8f887d", "#887d6f", "#93897b", "#9b9184", "#b5ada1", "#a89f92", "#8b857c", "#7b7063", "#6d6358", "#4f4841", "#6a6156", "#a7a299", "#df9d8c"}, "#4a423a", "#cfc7ba", "#ffffff",
        "..i....b.iii...." "0143002346776530" "0000000000000000", "#e0925a", "#e6b59a", "#e0a08f", "#5a4a42", "#241610"},
    {"goose", "canada", {"#17181b", "#17181b", "#6a5a48", "#2a2725", "#e6e3da", "#17181b", "#a4937d", "#a99a86", "#9c8c77", "#6f5f4d", "#6b5b49", "#5c4e40", "#42392f", "#1f1d1c", "#a1978a", "#232325"}, "#443a2f", "#c2ae92", "#ffffff",
        "..i....b.iii...." "0043002446766430" "0000000000000000", "#1c1c1f", "#131315", "#222225", "#141416", "#1d110a"},
    {"goose", "white", {"#f4f2ec", "#f4f2ec", "#f3f1eb", "#f3f1eb", "#f4f2ec", "#f4f2ec", "#f4f2ec", "#f5f3ee", "#f4f2ec", "#f3f1eb", "#f2f0ea", "#f0eee7", "#ebe8e0", "#f0eee7", "#f5f3ee", "#e78f45"}, "#d9d6cc", "#ffffff", "#ffffff",
        PLAIN, "#ea9a4a", "#efbd90", "#e9934a", "#b08a6a", "#6fa0c4"},
    {"swan", "white", {"#f6f4ef", "#f6f4ef", "#f6f4f0", "#f6f4f0", "#f5f3ee", "#f6f4ef", "#f6f4f0", "#f6f5f1", "#f6f4ef", "#f6f4f0", "#f5f3ee", "#f4f2ed", "#f2f0ea", "#f4f2ed", "#f6f5f1", "#29292b"}, "#dedbd2", "#ffffff", "#ffffff",
        PLAIN, "#e2822a", "#d8741f", "#2b2b2d", "#1a1a1c", "#1d110a"},
    {"swan", "black", {"#1b1a1c", "#1b1a1c", "#1d1c1e", "#1c1b1d", "#1a191b", "#1b1a1c", "#1d1c1e", "#201f21", "#1e1d1f", "#1e1d1f", "#1d1c1e", "#e9e6df", "#ece9e2", "#1c1b1d", "#232224", "#2b2b2d"}, "#0d0c0e", "#4a484b", "#ffffff",
        "................" "1155111234510511" "0000000000000000", "#b7261f", "#c9493a", "#2b2b2d", "#1a1a1c", "#c23a26"},
    {"heron", "grey", {"#22262d", "#b9bbbd", "#808a93", "#9aa2a9", "#eeede9", "#eceae5", "#dedddb", "#eae9e5", "#d9d8d5", "#8d969f", "#808992", "#4b535d", "#2a2f36", "#89919a", "#a7adb3", "#94875a"}, "#23272e", "#b9c0c6", "#ffffff",
        ".....kk........." "0143012113321211" "0000000000000000", "#d6a63d", "#c18a2c", "#93865a", "#3a342c", "#ead24d"},
    {"heron", "white", {"#f7f6f2", "#f7f6f2", "#f6f5f1", "#f7f6f2", "#f7f6f2", "#f7f6f2", "#f7f6f2", "#f7f6f3", "#f7f6f2", "#f6f5f1", "#f5f4f0", "#f4f3ef", "#f3f2ed", "#f4f3ef", "#f7f6f3", "#222325"}, "#dedcd4", "#ffffff", "#ffffff",
        PLAIN, "#e3ab30", "#d2951f", "#232426", "#151517", "#ead24d"},
    {"ostrich", "black", {"#a18e7f", "#b9a594", "#1a191a", "#1c1b1c", "#ad9a8b", "#b9a594", "#1b1a1b", "#1c1b1c", "#b89c89", "#1b1a1b", "#1c1b1c", "#ece8df", "#f0ece4", "#e6dfd0", "#2a2829", "#c3a28f"}, "#0d0d0d", "#3d3b3c", "#ffffff",
        "................" "1143112233322211" "0000000000000000", "#b79a86", "#9d8270", "#bd9d8a", "#3a322d", "#3a2413"},
    {"ostrich", "brown", {"#8d8073", "#a89a8c", "#6a5c50", "#74665a", "#968a7d", "#a89a8c", "#6f6155", "#7a6c60", "#ad9d8d", "#6c5e52", "#695b4f", "#8a7d70", "#a3978a", "#8f8274", "#8b7e71", "#b5a294"}, "#3f362f", "#a89a8a", "#ffffff",
        "................" "1143112233322211" "0000000000000000", "#a18e7c", "#8b7867", "#ab9888", "#3a322d", "#3a2413"},
};
enum { MANY = sizeof COATS / sizeof *COATS };
const char *const *bird_coats(Text kind) {
    static const struct { const char *kind, *names[6]; } BY[] = {{"sparrow", {"sparrow", "robin", "bluetit", "canary"}}, {"pigeon", {"blue", "white"}}, {"crow", {"black", "hooded", "magpie"}}, {"gull", {"grey", "black"}}, {"parrot", {"scarlet", "blue", "green", "white"}},
        {"hawk", {"redtail", "peregrine", "kestrel"}}, {"eagle", {"bald", "golden"}}, {"owl", {"tawny", "barn", "snowy", "horned"}}, {"chicken", {"red", "brown", "white", "barred"}}, {"duck", {"mallard", "hen", "white"}},
        {"goose", {"grey", "canada", "white"}}, {"swan", {"white", "black"}}, {"heron", {"grey", "white"}}, {"ostrich", {"black", "brown"}}, {NULL, {NULL}}};
    size_t i = 0;
    while (BY[i].kind && !recipe_is(kind, BY[i].kind)) i++;
    return BY[i].names;
}

typedef struct { D3 c[BIRD_ZONES], mark, edge, sheen, beak, tip, leg, claw, eye; Text how; } Worn;
static Worn worn(const BirdCoat *o) {
    Worn w = {.mark = HEX(o->mark), .edge = HEX(o->edge), .sheen = HEX(o->sheen), .beak = HEX(o->beak), .tip = HEX(o->tip), .leg = HEX(o->leg), .claw = HEX(o->claw), .eye = HEX(o->eye), .how = recipe_words(o->how)};
    for (int i = 0; i < BIRD_ZONES; i++) w.c[i] = HEX(o->c[i]);
    return w;
}
/// Of one colour: the kind's own order of light and dark, with that colour on its back.
static Worn dyed(Worn w, D3 c) {
    static const double LIGHT[BIRD_ZONES] = {.86, .92, 1., 1.05, 1.02, 1.18, 1.14, 1.32, 1.22, .94, .88, .66, .46, .56, 1.25, 1.};
    const D3 bare = w.c[ZONE_BARE];
    for (int i = 0; i < BIRD_ZONES; i++) w.c[i] = LIGHT[i] > 1. ? made_to(c, d3(.82, .79, .72), (LIGHT[i] - 1.) * .8) : made_dim(c, LIGHT[i]);
    w.c[ZONE_BARE] = bare, w.mark = made_dim(c, .28), w.edge = made_to(c, d3(.86, .82, .74), .5), w.sheen = made_lit(c, 1.6);
    w.how = recipe_words("..k......iii...." "1232111224543221" "0000000000000000");
    return w;
}

static void named(Mem *m, RTextMats *all, const char *name, RLayers of) { PUSH(m, *all, (RTextMat){recipe_words(name), {of}}); }
static RField noise(RPatternKind kind, double size, D3 by, uint32_t seed) { RPattern p = made_pattern(kind, size); p.seed = seed, p.stretch = by, p.octaves = 3; return made_noise(p); }
static void feathers(Mem *m, const RBirdRecipe *r, const Worn *w, bool skin, uint32_t seed, RLayers *out) {
    RBirdRecipe *own = made_copy(m, r, 1, sizeof *own);
    const RFieldPlume of = {.of = {.of = own}, .marks = w->how, .skin = skin};
#define IS(what) ({ RFieldPlume is_ = of; is_.is_ = PLUME_IS_##what; (RField){.is = FIELD_PLUME, .plume = is_}; })
    COAT(.color = made_ramp(m, IS(TONE), w->c, BIRD_ZONES), .rough = MAYBE(IS(ROUGH)), .metal = MAYBE(NUM(0.)), .height = MAYBE(IS(HIGH)));
    PLATE(w->mark, BY(IS(MARK), .92));
    PLATE(w->edge, BY(IS(EDGE), .95));
    // No two parts of a bird are the same colour by the last shade.
    const double size = r->height;
    SHADE(d3(.80, .78, .76), BY(STEPS(noise(PATTERN_KIND_FBM, .22 * size, d3(1., 1., 1.), seed + 1), .45, .75), .55));
    SHADE(d3(1.14, 1.12, 1.08), BY(STEPS(noise(PATTERN_KIND_FBM, .16 * size, d3(1., 1., 1.), seed + 2), .50, .80), .6));
    SHADE(d3(.16, .145, .14), TURNED(IS(SHADE)));
    COAT(.color = ONE(w->sheen), .rough = MAYBE(NUM(.36)), .mask = MAYBE(BY(IS(SHEEN), .50)));
    PLATE(made_to(w->mark, d3(.30, .25, .20), .5), BY(IS(SHAFT), .42));
#undef IS
}
/// Horn: grown in fine layers along it.
static void horn(Mem *m, D3 base, D3 tip, D3 from, D3 to, double size, double rough, uint32_t seed, RLayers *out) {
    const RField along = noise(PATTERN_KIND_FBM, .035 * size, d3(3., .5, 3.), seed);
    const RField far = {.is = FIELD_TOWARD, .toward = {from, to}};
    COAT(.color = RAMP(PLUS(far, BY(LESS(along, NUM(.5)), .25)), made_dim(base, .92), base, base, made_to(base, tip, .6), tip), .rough = MAYBE(PLUS(BY(along, .14), NUM(rough))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(along, .0011 * size)));
    SHADE(d3(.45, .40, .36), BY(CAVITY(.02 * size), .8));
}
void bird_coat(Mem *m, const RBirdRecipe *r, const BirdBare *p, const BirdLooks *k, RTextMats *all) {
    const BirdCoat *coat = NULL;
    for (int i = 0; i < MANY && !coat; i++) if (recipe_is(r->kind, COATS[i].kind) && (!k->coat.n || recipe_is(k->coat, COATS[i].name))) coat = &COATS[i];
    if (!coat) give_up("a bird's coat that nobody has");
    Worn w = worn(coat);
    if (k->dye.is) w = dyed(w, k->dye.v);
    if (k->beak.is) w.beak = k->beak.v, w.tip = made_dim(k->beak.v, .8);
    if (k->legs.is) w.leg = w.c[ZONE_BARE] = k->legs.v;
    if (k->eyes.is) w.eye = k->eyes.v;
    const double size = p->size;
    const uint32_t seed = k->seed * 89;
    RLayers skin = {0}, loose = {0};
    feathers(m, r, &w, true, seed, &skin);
    feathers(m, r, &w, false, seed, &loose);
    named(m, all, "Plumage", skin);
    named(m, all, "Feather", loose);
    {
        RLayers of = {0}, *out = &of;
        horn(m, w.beak, w.tip, p->beak, p->tip, size, .34, seed + 11, out);
        named(m, all, "Beak", of);
    }
    {
        RLayers of = {0}, *out = &of;
        COAT(.color = ONE(HEX("#b0665e")), .rough = MAYBE(NUM(.34)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
        SHADE(d3(.45, .36, .36), BY(CAVITY(.02 * size), .8));
        named(m, all, "Tongue", of);
    }
    {
        // The pupil and the ring round it, on both balls.
        RLayers of = {0}, *out = &of;
        const double b = p->ball;
#define BALL(x_, r_) ((RField){.is = FIELD_BALL, .ball = {d3((x_) * p->eye.c[0], p->eye.c[1], p->eye.c[2]), d3(b * (r_), b * (r_), b * (r_))}})
#define ROUND(r_, a_, b_) MOST(STEPS(BALL(1., r_), a_, b_), STEPS(BALL(-1., r_), a_, b_))
        const RField rays = noise(PATTERN_KIND_FBM, .16 * b, d3(1., 1., 1.), seed + 21);
        const bool dark = made_luma(w.eye) < .02;
        COAT(.color = ONE(HEX("#120d0b")), .rough = MAYBE(NUM(.06)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
        COAT(.color = RAMP(rays, made_dim(w.eye, .55), w.eye, made_lit(w.eye, 1.25)), .mask = MAYBE(ROUND(.92, 1.04, .96)));
        SHADE(d3(.35, .30, .28), TIMES(ROUND(.92, 1.04, .96), TURNED(ROUND(.80, 1.08, .90))));
        PLATE(d3(.004, .004, .004), ROUND(dark ? .62 : .46, 1.05, .97));
#undef ROUND
#undef BALL
        named(m, all, "Eye", of);
    }
    {
        RLayers of = {0}, *out = &of;
        const bool bare = recipe_is(r->kind, "parrot") || recipe_is(r->kind, "pigeon");
        const D3 lid = made_to(made_dim(w.c[ZONE_FACE], .55), recipe_is(r->kind, "gull") ? HEX("#d08a3a") : w.leg, bare ? .4 : .15);
        COAT(.color = ONE(lid), .rough = MAYBE(NUM(.5)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(noise(PATTERN_KIND_CELLS, .010 * size, d3(1., 1., 1.), seed + 31), .0008 * size)));
        named(m, all, "Lid", of);
    }
    {
        // Broad plates down the front of the shank and over each toe, small ones beside them.
        RLayers of = {0}, *out = &of;
        const RField cells = noise(PATTERN_KIND_CELLS, .034 * size * p->leg / (.027 * size), d3(1., 1., 1.6), seed + 41), dust = noise(PATTERN_KIND_FBM, .10 * size, d3(1., 1., 1.), seed + 42);
        COAT(.color = RAMP(cells, made_dim(w.leg, .62), w.leg, made_lit(w.leg, 1.12)), .rough = MAYBE(PLUS(NUM(.46), BY(dust, .16))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(STEPS(cells, 0., .5), .0035 * size * p->leg / (.027 * size))));
        SHADE(d3(.62, .56, .50), BY(STEPS(dust, .45, .75), .6));
        SHADE(d3(.40, .35, .32), BY(CAVITY(.02 * size), .8));
        named(m, all, "Leg", of);
    }
    if (p->claws) { RLayers of = {0}; horn(m, w.claw, made_dim(w.claw, .7), d3(0., 0., .1 * size), d3(0., 0., 0.), size, .32, seed + 51, &of); named(m, all, "Claw", of); }
    if (p->comb) {
        RLayers of = {0}, *out = &of;
        const RField grain = noise(PATTERN_KIND_CELLS, .012 * size, d3(1., 1., 1.), seed + 61);
        COAT(.color = RAMP(noise(PATTERN_KIND_FBM, .06 * size, d3(1., 1., 1.), seed + 62), HEX("#8f1712"), HEX("#c0231a"), HEX("#d0342a")), .rough = MAYBE(PLUS(NUM(.42), BY(grain, .14))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(grain, .0016 * size)));
        named(m, all, "Comb", of);
    }
}
