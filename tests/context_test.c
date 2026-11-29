#include <arch/context.h>
#include <pmm.h>
#include <panic.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned int allocations, releases, maps;
static int budget = -1;
static uint64_t pages[8];
static void entry(void) {}
hal_phys_addr_t hal_memory_space_alloc(struct address_space *space, hal_virt_addr_t address, unsigned int permissions) {
    assert(space && address >= 0x10000 && address < 0x18000);
    assert(permissions == (HAL_MEMORY_READ | HAL_MEMORY_WRITE | HAL_MEMORY_USER));
    unsigned int index = (address - 0x10000) / HAL_PAGE_SIZE;
    if (!budget || pages[index]) return 0;
    if (budget > 0) --budget;
    ++maps; return pages[index] = ++allocations * HAL_PAGE_SIZE;
}
bool hal_memory_space_unmap(struct address_space *space, hal_virt_addr_t address, hal_phys_addr_t *out) {
    assert(space && out && address >= 0x10000 && address < 0x18000);
    unsigned int index = (address - 0x10000) / HAL_PAGE_SIZE;
    assert(pages[index]); *out = pages[index]; pages[index] = 0; --maps; return true;
}
enum pmm_result pmm_free_page(uint64_t physical) { assert(physical && !(physical & HAL_PAGE_MASK)); ++releases; return PMM_OK; }
__attribute__((noreturn)) void kernel_panic(enum kernel_error code, const char *message, const char *file, unsigned int line) {
    (void)code; fprintf(stderr,"%s:%u: %s\n",file,line,message); abort();
}
int main(void) {
    _Alignas(16) unsigned char storage[288];
    struct hal_execution_context context = {0}, original;
    memset(storage,0xa5,sizeof storage);
    uintptr_t base = (uintptr_t)storage + 16;
    assert(hal_context_initialize(&context,base,256,entry));
    const uintptr_t *frame = (const void *)x86_context(&context)->rsp;
    assert((uintptr_t)frame == base + 256 - 64 && !((uintptr_t)frame & 15));
    for (unsigned int i=0;i<8;++i) assert(frame[i] == (i==6 ? (uintptr_t)entry:0));
    assert(((uintptr_t)(frame+7) & 15)==8);
    for (unsigned int i=0;i<16;++i) assert(storage[i]==0xa5 && storage[272+i]==0xa5);
    original=context;
    assert(!hal_context_initialize(NULL,base,256,entry));
    assert(!hal_context_initialize(&context,base,256,NULL));
    assert(!hal_context_initialize(&context,base+1,256,entry));
    assert(!hal_context_initialize(&context,base,63,entry));
    assert(!hal_context_initialize(&context,base,255,entry));
    assert(!hal_context_initialize(&context,UINTPTR_MAX-15,64,entry));
    assert(!hal_context_initialize(&context,0,256,entry));
    assert(!memcmp(&context,&original,sizeof context));
    struct hal_user_context user;
    assert(hal_context_user_stack_pointer(0x18000)==0x17ff8);
    assert(!hal_context_user_stack_pointer(HAL_PAGE_SIZE));
    assert(!hal_context_user_stack_pointer(0x18001));
    assert(!hal_context_user_stack_pointer(HAL_USER_ADDRESS_END+16));
    assert(hal_context_user_initialize(&user,0x400000,0x17ff8,42));
    assert(user.entry==0x400000 && user.stack==0x17ff8 && user.argument==42);
    assert(!hal_context_user_initialize(&user,0,0x17ff8,0));
    assert(!hal_context_user_initialize(&user,HAL_USER_ADDRESS_END,0x17ff8,0));
    assert(!hal_context_user_initialize(&user,0x400000,HAL_USER_ADDRESS_END,0));
    struct interrupt_frame returning = {.cs=USER_CS,.ss=USER_DS,.rip=0x400000,.rsp=0x17ff8,.rflags=0x202};
    assert(x86_user_return_valid(&returning));
    const uint64_t forbidden[] = {1ull<<12,1ull<<13,1ull<<14,1ull<<17};
    for (size_t i=0;i<sizeof forbidden/sizeof *forbidden;++i) {
        returning.rflags=0x202|forbidden[i]; assert(!x86_user_return_valid(&returning));
    }
    returning.rflags=0x202; returning.cs=KERNEL_CS; assert(!x86_user_return_valid(&returning));
    returning.cs=USER_CS; returning.ss=KERNEL_DS; assert(!x86_user_return_valid(&returning));
    returning.ss=USER_DS; returning.rsp=HAL_USER_ADDRESS_END; assert(!x86_user_return_valid(&returning));
    returning.rsp=0x17ff8; returning.rip=HAL_USER_ADDRESS_END; assert(!x86_user_return_valid(&returning));
    assert(!x86_user_return_valid(NULL));
    struct address_space space={0}; uint64_t stack=123;
    assert(!hal_context_user_stack_map(&space,0x10001,4,&stack));
    assert(!hal_context_user_stack_map(&space,0x10000,0,&stack));
    assert(!hal_context_user_stack_map(&space,HAL_USER_ADDRESS_END-HAL_PAGE_SIZE,2,&stack));
    assert(stack==123 && !allocations);
    for (budget=0;budget<4;++budget) {
        int available=budget; unsigned int before=allocations, freed=releases;
        assert(!hal_context_user_stack_map(&space,0x10000,4,&stack));
        assert(!maps && allocations-before==(unsigned int)available && releases-freed==(unsigned int)available && stack==123);
        budget=available;
    }
    budget=-1; pages[2]=0xf000; maps=1;
    assert(!hal_context_user_stack_map(&space,0x10000,4,&stack));
    assert(maps==1 && pages[2]==0xf000 && !pages[0] && !pages[1]);
    pages[2]=0; maps=0;
    assert(hal_context_user_stack_map(&space,0x10000,4,&stack) && maps==4 && stack==0x13ff8);
    puts("OK: contexto opaco, frame SysV, limites, retorno de usuario e rollback de pilha.");
}
