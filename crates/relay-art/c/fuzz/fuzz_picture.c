// A picture named in an ask, whatever kind it is: PNG, WebP, JPEG.
#define OWN_CHANGES
#include "fuzz/fuzz_file.h"
#include "ask/look.h"
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) { return file_changed(p, n, most_, seed); }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Picture o = {0};
    const char *why = NULL;
    if (!look_picture(&m, p, n, &o, &why) && (!why || !*why)) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
