// Under the checker for unset memory alone (run.sh, CHECK=unset): libFuzzer is not built for it, so that what it writes into a text would look as if nobody had.
#include <sanitizer/msan_interface.h>
#include <stdint.h>
size_t __real_LLVMFuzzerMutate(uint8_t *p, size_t n, size_t most);
size_t __wrap_LLVMFuzzerMutate(uint8_t *p, size_t n, size_t most);
size_t __wrap_LLVMFuzzerMutate(uint8_t *p, size_t n, size_t most) {
    n = __real_LLVMFuzzerMutate(p, n, most);
    __msan_unpoison(&n, sizeof n);
    __msan_unpoison(p, n);
    return n;
}
