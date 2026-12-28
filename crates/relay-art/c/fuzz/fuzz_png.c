// PNG, as the file has it and as four bytes a pixel.
#define OWN_CHANGES
#include "fuzz/fuzz_file.h"
#include "file/png.h"
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) { return file_changed(p, n, most_, seed); }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Wrong w;
    for (int k = 0; k < 3; k++) {
        Png o = {0};
        if (k < 2 ? png_read(&m, p, n, k, &o, &w) : png_rgba(&m, p, n, &o, &w)) {
            if (o.px.n != (uint64_t)o.row * o.high) give_up("not as many bytes as rows");
            LOOK(o.px);
        } else if (!w.why[0]) give_up("refused without a reason");
    }
    mem_close(&m);
    return 0;
}
