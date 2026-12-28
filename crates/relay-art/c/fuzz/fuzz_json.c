// JSON: read, written, read again and written the same.
#include "fuzz/fuzz.h"
#include "file/json.h"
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
        double x;
        uint64_t u;
        (void)json_f64(&j, &x); (void)json_u64(&j, &u);
        (void)json_get(&j, "a"); (void)json_at(&j, 1);
    } else if (!w.why[0]) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
