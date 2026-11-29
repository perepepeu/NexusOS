#include <hal/memory_backend.h>
#include <address_space.h>
#include <hal/interrupts.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint64_t frames[160][HAL_PAGE_SIZE / sizeof(uint64_t)];
static bool used[160];
static int budget = -1;
static unsigned int invalidations, flushes;
static unsigned int index_of(uint64_t physical) {
    if (physical >= 0x100000000ull) physical -= 0x100000000ull;
    return (physical & HAL_PAGE_MASK) || physical / HAL_PAGE_SIZE >= 160 ? 160 : physical / HAL_PAGE_SIZE;
}
static uint64_t allocate(void *context) {
    (void)context; if (!budget) return 0;
    for (unsigned int i = 3; i < 160; ++i) if (!used[i]) {
        used[i] = true; memset(frames[i], 0, sizeof frames[i]);
        if (budget > 0) --budget;
        return 0x100000000ull + i * HAL_PAGE_SIZE;
    }
    return 0;
}
static void release(void *context, uint64_t physical) {
    (void)context; unsigned int i = index_of(physical);
    assert(i >= 3 && i < 160 && used[i]); used[i] = false;
}
static void *access_frame(void *context, uint64_t physical) {
    (void)context; unsigned int i = index_of(physical); return i < 160 && used[i] ? frames[i] : NULL;
}
static bool allocated(void *context, uint64_t physical) {
    return physical >= 0x100000000ull && access_frame(context, physical);
}
static void invalidate(void *context, uint64_t address) { (void)context; (void)address; ++invalidations; }
static void flush(void *context) { (void)context; ++flushes; }
static unsigned int count(void) { unsigned int n = 0; for (unsigned int i = 0; i < 160; ++i) n += used[i]; return n; }
static unsigned int fault_calls;
static bool user_fault(const struct hal_fault_info *fault, void *context) {
    assert(context == &fault_calls && fault->address_valid); ++fault_calls; return true;
}
int main(void) {
    const unsigned int ro = HAL_MEMORY_READ | HAL_MEMORY_USER, rw = ro | HAL_MEMORY_WRITE, rx = ro | HAL_MEMORY_EXECUTE;
    assert(HAL_PAGE_SIZE == 4096 && !(HAL_PAGE_SIZE & HAL_PAGE_MASK));
    for (unsigned int p = 0; p < 32; ++p) {
        bool valid = !(p & ~15u) && (p & HAL_MEMORY_READ) &&
            (p & (HAL_MEMORY_WRITE | HAL_MEMORY_EXECUTE)) != (HAL_MEMORY_WRITE | HAL_MEMORY_EXECUTE);
        assert(hal_memory_permissions_valid(p, !!(p & HAL_MEMORY_USER)) == valid);
    }
    used[1] = used[2] = true; frames[1][511] = 0x2007; frames[2][0] = 0x87;
    struct hal_memory_context context = {{allocate,release,access_frame,allocated,invalidate,flush},NULL,HAL_PAGE_SIZE,52};
    struct address_space a = {0}, b = {0}; struct hal_memory_space_stats stats;
    struct hal_memory_mapping mapping;
    assert(!hal_memory_space_ready(&a) && !hal_memory_space_id(&a));
    budget = 0; assert(!hal_memory_space_create_with(&a, &context) && count() == 2); budget = -1;
    assert(hal_memory_space_create_with(&a, &context) && hal_memory_space_ready(&a));
    assert(!hal_memory_space_create_with(&a, &context) && count() == 3);
    assert(hal_memory_space_query(&a, 0xffffff8000000123ull, &mapping) && !(mapping.permissions & HAL_MEMORY_USER));
    for (int n = 0; n < 4; ++n) {
        budget = n; unsigned int before = count();
        assert(!hal_memory_space_alloc(&a, USER_CODE_BASE, rx) && count() == before);
        assert(hal_memory_space_stats(&a, &stats) && !stats.pages && stats.tables == 1);
    }
    budget = -1;
    assert(!hal_memory_space_alloc(&a, 0, rw) && !hal_memory_space_alloc(&a, USER_ADDRESS_END, rw));
    assert(!hal_memory_space_alloc(&a, USER_CODE_BASE, rw | HAL_MEMORY_EXECUTE));
    uint64_t code = hal_memory_space_alloc(&a, USER_CODE_BASE, rx);
    assert(code >= 0x100000000ull && hal_memory_space_query(&a, USER_CODE_BASE + 3, &mapping));
    assert(mapping.physical == code + 3 && mapping.permissions == rx && mapping.page_size == HAL_PAGE_SIZE);
    char payload[] = "loader", result[sizeof payload];
    assert(hal_memory_space_copy(&a, USER_CODE_BASE, payload, sizeof payload, true));
    assert(!hal_memory_user_copy(&a, USER_CODE_BASE, payload, sizeof payload, true));
    assert(hal_memory_user_copy(&a, USER_CODE_BASE, result, sizeof result, false) && !memcmp(result,payload,sizeof result));
    assert(hal_memory_user_check(&a, UINT64_MAX, 0, true));
    uint64_t data = hal_memory_space_alloc(&a, USER_DATA_BASE, rw); assert(data);
    char two[2] = {17,19}, zero[2] = {99,99};
    assert(!hal_memory_user_copy(&a, USER_DATA_BASE + HAL_PAGE_MASK, two, 2, true));
    assert(hal_memory_user_copy(&a, USER_DATA_BASE + HAL_PAGE_MASK, zero, 1, false) && zero[0] == 0);
    assert(hal_memory_space_alloc(&a, USER_DATA_BASE + HAL_PAGE_SIZE, rw));
    assert(hal_memory_user_copy(&a, USER_DATA_BASE + HAL_PAGE_MASK, two, 2, true));
    assert(hal_memory_user_copy(&a, USER_DATA_BASE + HAL_PAGE_MASK, zero, 2, false) && !memcmp(two,zero,2));
    assert(hal_memory_space_protect(&a, USER_DATA_BASE, ro));
    assert(!hal_memory_user_check(&a, USER_DATA_BASE, 1, true));
    assert(!hal_memory_space_protect(&a, USER_DATA_BASE, rw | HAL_MEMORY_EXECUTE));
    assert(hal_memory_space_create_with(&b, &context));
    assert(hal_memory_space_id(&a) != hal_memory_space_id(&b));
    unsigned int before = count();
    budget = 0; assert(!hal_memory_space_map(&b, USER_DATA_BASE, data, rw) && count() == before); budget = -1;
    assert(hal_memory_space_map(&b, USER_DATA_BASE, data, rw));
    assert(!hal_memory_space_map(&b, USER_DATA_BASE, data, rw));
    assert(hal_memory_space_protect(&b, USER_DATA_BASE, ro));
    assert(hal_memory_space_destroy_with(&b, context.kernel_space) && allocated(NULL,data)); /* Borrowed. */
    assert(!hal_memory_space_destroy_with(&a, hal_memory_space_id(&a)) && hal_memory_space_ready(&a));
    uint64_t returned;
    assert(hal_memory_space_unmap(&a, USER_CODE_BASE, &returned) && returned == code && allocated(NULL,code));
    release(NULL,returned); returned = 1;
    assert(!hal_memory_space_unmap(&a, USER_CODE_BASE, &returned) && !returned);
    assert(hal_memory_space_destroy_with(&a, context.kernel_space) && count() == 2);
    assert(hal_memory_space_stats(&a,&stats) && !stats.ready && !stats.pages && !stats.tables);
    assert(!hal_memory_space_destroy_with(&a, context.kernel_space) && invalidations && flushes);
    struct hal_fault_info fault = {.kind=HAL_FAULT_PAGE,.from_user=true,.address_valid=true};
    assert(hal_memory_page_fault_dispatch(&fault,user_fault,&fault_calls) && fault_calls == 1);
    fault.from_user=false; assert(!hal_memory_page_fault_dispatch(&fault,user_fault,&fault_calls));
    fault.from_user=true;fault.critical=true;assert(!hal_memory_page_fault_dispatch(&fault,user_fault,&fault_calls));
    fault.critical=false;fault.address_valid=false;assert(!hal_memory_page_fault_dispatch(&fault,user_fault,&fault_calls));
    assert(!hal_memory_page_fault_dispatch(NULL,user_fault,&fault_calls));
    assert(hal_interrupts_enabled());
    puts("OK: opaque memory HAL, RX/RW/USER/W^X, OOM rollback, protect/unmap, borrowed ownership, buffer preflight and page-fault policy.");
}
