// JSON: read, written, read again and written the same; each key found where it is; and each number, told in our own shortest digits, read back as itself.
#include "fuzz/fuzz.h"
#include "file/json.h"
static void looked(const Json *j) {
    double x, y;
    float f;
    switch (j->kind) {
        case JSON_LIST: for (size_t i = 0; i < j->n; i++) { if (json_at(j, i) != &j->list[i]) give_up("a list has another thing there"); looked(&j->list[i]); } break;
        case JSON_OBJECT:
            for (size_t i = 0; i < j->n; i++) { if (json_get_n(j, j->pairs[i].key, j->pairs[i].len) != &j->pairs[i].is) give_up("a key is not found, or found elsewhere"); looked(&j->pairs[i].is); }
            if (json_get(j, "no such key, \x01")->kind != JSON_NULL) give_up("a key is found that is not there");
            break;
        case JSON_NUMBER: {
            if (!json_f64(j, &x)) break;
            char t[REAL_ROOM];
            Json own = {.kind = JSON_NUMBER, .text = t, .n = real_text(x, t)};
            if (!json_f64(&own, &y) || memcmp(&x, &y, sizeof x)) give_up("a number told and read again is another");
            f = (float)x;
            if (f - f != 0.f) break;
            own.n = real32_text(f, t);
            if (!json_f64(&own, &y) || (float)y != f) give_up("a float told and read again is another");
            break;
        }
        default:;
    }
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Json j, k;
    JsonWrong w;
    if (json_read(&m, p, n, &j, &w)) {
        JsonOut a = json_out(&m, n & 1), b = json_out(&m, n & 1);
        json_put(&a, &j);
        if (!json_read(&m, a.to.p, a.to.n, &k, &w)) give_up("what was written is not read");
        json_put(&b, &k);
        if (a.to.n != b.to.n || memcmp(a.to.p, b.to.p, a.to.n)) give_up("read again it is another");
        looked(&j);
        double x;
        uint64_t u;
        (void)json_f64(&j, &x); (void)json_u64(&j, &u);
        (void)json_get(&j, "a"); (void)json_at(&j, 1);
    } else if (!w.why[0]) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
