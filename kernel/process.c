#include <hal/time.h>
#include <process_internal.h>
#include <hal/cpu.h>
#include <hal/interrupts.h>
#include <hal/memory_backend.h>
#include <process_runtime.h>
#include <vmm.h>
#include <pmm.h>
#include <panic.h>
#include <log.h>
#include <process_resources.h>
#include <heap.h>
#include <address_space.h>
#include <user_mode.h>
#include <syscall.h>
#include <elf64.h>
#include <programs.h>
#include <vfs.h>
#include <gui_ipc.h>
#include <graphics_surfaces.h>

enum { STACK_PAGES = PROCESS_STACK_PAGES, STACK_STRIDE = PROCESS_STACK_STRIDE };
static struct process_manager manager;
static struct address_space user_spaces[PROCESS_MAX];
static uint64_t stack_window;
static int fail_after = -1;
static void activate_context(unsigned int next) {
    int pcb = process_core_find(&manager, manager.tasks[next].info.pid); KASSERT(pcb >= 0);
    struct address_space *space = manager.processes[pcb].space;
    KASSERT(hal_memory_space_activate(space));
    hal_context_set_kernel_stack(manager.tasks[next].stack ? manager.tasks[next].stack + STACK_PAGES * HAL_PAGE_SIZE : 0);
}

static void release_stack(struct thread_control_block *p) {
    if (!p->stack) return;
    for (unsigned int j = 0; j < STACK_PAGES; ++j) {
        uint64_t physical;
        KASSERT(hal_memory_unmap(p->stack + j * HAL_PAGE_SIZE, &physical) == HAL_MEMORY_OK);
        KASSERT(pmm_free_page(physical) == PMM_OK);
    }
    p->stack = 0; p->context = (struct hal_execution_context){0};
}
static void reap_stacks(void) {
    for (unsigned int i = 1; i < THREAD_MAX; ++i)
        if (i != manager.current && manager.tasks[i].info.state == PROCESS_TERMINATED) release_stack(&manager.tasks[i]);
    for (unsigned int i = 0; i < PROCESS_MAX; ++i)
        if (manager.processes[i].used && manager.processes[i].info.state == PROCESS_TERMINATED &&
                manager.processes[i].info.pid != process_current_pid()) {
            process_resources_reap(manager.processes[i].info.pid);
            graphics_surfaces_reap(manager.processes[i].info.pid);
            gui_ipc_reap(manager.processes[i].info.pid);
            vfs_process_reap(manager.processes[i].info.pid);
            if (manager.processes[i].space) {
                KASSERT(address_space_destroy(manager.processes[i].space)); manager.processes[i].space = 0;
            }
        }
}
bool process_owner_alive(uint64_t pid) {
    int pcb = process_core_find(&manager, pid);
    return pid && pcb >= 0 && manager.processes[pcb].info.state != PROCESS_TERMINATED;
}
static void schedule(void) {
    unsigned int old = manager.current;
    reap_stacks();
    int next = process_core_pick(&manager, hal_time_ticks());
    KASSERT(next >= 0); /* Idle deve estar pronto quando todas as demais bloqueiam. */
    KASSERT(process_core_queue_valid(&manager));
    if ((unsigned int)next != old) {
        activate_context((unsigned int)next);
        hal_context_switch(&manager.tasks[old].context, &manager.tasks[next].context);
        reap_stacks();
    }
}
__attribute__((noreturn)) static void trampoline(void) {
    reap_stacks();
    struct thread_control_block *p = &manager.tasks[manager.current];
    KASSERT(hal_context_kernel_stack() == p->stack + STACK_PAGES * HAL_PAGE_SIZE);
    hal_interrupt_enable();
    p->entry(p->argument);
    thread_exit(0);
}
static uintptr_t allocate_stack(int slot) {
    uintptr_t stack = stack_window + (unsigned int)slot * STACK_STRIDE + HAL_PAGE_SIZE;
    unsigned int mapped = 0;
    for (; mapped < STACK_PAGES; ++mapped) {
        uint64_t physical;
        if (fail_after == 0) break;
        if (fail_after > 0) --fail_after;
        if (hal_memory_alloc(stack + mapped * HAL_PAGE_SIZE, HAL_MEMORY_READ | HAL_MEMORY_WRITE, &physical) != HAL_MEMORY_OK) break;
    }
    if (mapped != STACK_PAGES) {
        while (mapped) {
            uint64_t physical;
            KASSERT(hal_memory_unmap(stack + --mapped * HAL_PAGE_SIZE, &physical) == HAL_MEMORY_OK);
            KASSERT(pmm_free_page(physical) == PMM_OK);
        }
        return 0;
    }
    return stack;
}
static void setup_context(struct thread_control_block *p, uintptr_t stack, void (*entry)(void *), void *argument) {
    p->stack = stack; p->entry = entry; p->argument = argument;
    KASSERT(hal_context_initialize(&p->context, stack, STACK_PAGES * HAL_PAGE_SIZE, trampoline));
}
static void idle_entry(void *argument) {
    (void)argument;
    for (;;) {
        graphics_surfaces_collect();
        hal_interrupt_state_t flags = hal_interrupt_save();
        if (!process_core_has_ready(&manager)) hal_idle_wait();
        hal_interrupt_restore(flags); process_yield();
    }
}
bool process_init(void) {
    struct vmm_stats v; vmm_get_stats(&v);
    hal_interrupt_state_t flags = hal_interrupt_save();
    if (manager.ready || !v.ready || v.window_size < (1ull << 31) + THREAD_MAX * STACK_STRIDE) { hal_interrupt_restore(flags); return false; }
    stack_window = v.window_base + (1ull << 31);
    KASSERT(process_core_init(&manager));
    uintptr_t stack = allocate_stack(1);
    if (!stack) { manager = (struct process_manager){0}; hal_interrupt_restore(flags); return false; }
    KASSERT(process_core_add_idle(&manager));
    setup_context(&manager.tasks[1], stack, idle_entry, 0);
    hal_interrupt_restore(flags); return true;
}
static uint64_t create(const char *name, void (*entry)(void *), void *argument, bool thread) {
    if (!manager.ready || !name || !*name || !entry) return 0;
    KASSERT(hal_interrupts_enabled()); hal_interrupt_state_t flags = hal_interrupt_save();
    int slot = process_core_free_slot(&manager);
    if (slot < 0) { hal_interrupt_restore(flags); return 0; }
    uintptr_t stack = allocate_stack(slot);
    if (!stack) { hal_interrupt_restore(flags); return 0; }
    int created = thread ? thread_core_create(&manager, name) : process_core_create(&manager, name);
    if (created < 0) {
        struct thread_control_block temporary = {.stack = stack}; release_stack(&temporary);
        hal_interrupt_restore(flags); return 0;
    }
    KASSERT(created == slot);
    struct thread_control_block *p = &manager.tasks[slot];
    setup_context(p, stack, entry, argument);
    uint64_t id = thread ? p->info.tid : p->info.pid;
    hal_interrupt_restore(flags); return id;
}
uint64_t process_create(const char *name, void (*entry)(void *), void *argument) { return create(name, entry, argument, false); }
uint64_t thread_create(const char *name, void (*entry)(void *), void *argument) {
    hal_interrupt_state_t flags = hal_interrupt_save(); int pcb = process_core_find(&manager, process_current_pid());
    bool user = pcb >= 0 && manager.processes[pcb].info.user_mode; hal_interrupt_restore(flags);
    return user ? 0 : create(name, entry, argument, true);
}
uint64_t process_current_pid(void) { return manager.ready ? manager.tasks[manager.current].info.pid : 0; }
uint64_t thread_current_tid(void) { return manager.ready ? manager.tasks[manager.current].info.tid : 0; }
void process_on_tick(uint64_t now) { process_core_tick(&manager, now); }
void process_preempt(void) {
    if (!process_core_should_preempt(&manager)) return;
    KASSERT(!hal_interrupts_enabled());
    unsigned int old = manager.current;
    manager.tasks[old].info.state = PROCESS_READY;
    int next = process_core_pick(&manager, hal_time_ticks());
    KASSERT(next >= 0 && process_core_queue_valid(&manager));
    if ((unsigned int)next != old) {
        ++manager.preemptions;
        activate_context((unsigned int)next);
        /* O contexto interrompido permanece na pilha anterior. O backend
         * restaura o estado ao retomar. Nenhuma limpeza e feita no handler. */
        hal_context_switch(&manager.tasks[old].context, &manager.tasks[next].context);
    }
}
void process_preempt_disable(void) {
    if (!manager.ready) return;
    KASSERT(hal_interrupts_enabled()); hal_interrupt_state_t flags = hal_interrupt_save();
    KASSERT(manager.tasks[manager.current].preempt_depth != UINT32_MAX);
    ++manager.tasks[manager.current].preempt_depth; hal_interrupt_restore(flags);
}
void process_preempt_enable(void) {
    if (!manager.ready) return;
    KASSERT(hal_interrupts_enabled()); hal_interrupt_state_t flags = hal_interrupt_save();
    struct thread_control_block *t = &manager.tasks[manager.current];
    KASSERT(t->preempt_depth); --t->preempt_depth;
    if (!t->preempt_depth && t->reschedule_pending && process_core_should_preempt(&manager)) {
        ++manager.preemptions; t->info.state = PROCESS_READY; schedule();
    }
    hal_interrupt_restore(flags);
}
void scheduler_snapshot(struct scheduler_info *out) {
    if (!out) return;
    hal_interrupt_state_t flags = hal_interrupt_save();
    *out = (struct scheduler_info){manager.switches, manager.preemptions, manager.deferred_ticks,
        manager.ready_count, SCHEDULER_QUANTUM_TICKS, manager.slice_ticks};
    hal_interrupt_restore(flags);
}
bool thread_suspend(uint64_t tid) {
    if (!manager.ready) return false;
    KASSERT(hal_interrupts_enabled()); hal_interrupt_state_t flags = hal_interrupt_save();
    bool self = tid == thread_current_tid();
    bool ok = thread_core_suspend(&manager, tid);
    if (ok && self) schedule();
    hal_interrupt_restore(flags); return ok;
}
bool thread_resume(uint64_t tid) {
    KASSERT(hal_interrupts_enabled()); hal_interrupt_state_t flags = hal_interrupt_save();
    bool ok = thread_core_resume(&manager, tid); hal_interrupt_restore(flags); return ok;
}
bool process_keyboard_block(void) {
    if (!manager.ready) return false;
    KASSERT(!hal_interrupts_enabled());
    KASSERT(process_core_block(&manager, PROCESS_BLOCK_INPUT, 0, hal_time_ticks()));
    schedule(); return true;
}
void process_keyboard_wake(void) { process_core_input_wake(&manager); }
uint64_t process_event_sequence(struct process_event *event) {
    KASSERT(event && hal_interrupts_enabled());
    hal_interrupt_state_t flags=hal_interrupt_save();uint64_t value=event->sequence;hal_interrupt_restore(flags);return value;
}
bool process_event_wait(struct process_event *event,uint64_t observed) {
    return process_event_wait_timeout(event,observed,0);
}
bool process_event_wait_timeout(struct process_event *event,uint64_t observed,uint64_t ticks) {
    if (!event || !manager.ready) return false;
    KASSERT(hal_interrupts_enabled());hal_interrupt_state_t flags=hal_interrupt_save();
    if (event->sequence!=observed) { hal_interrupt_restore(flags);return true; }
    bool ok=process_core_event_block(&manager,(uint64_t)(uintptr_t)event,hal_time_ticks(),ticks);
    if (ok) schedule();
    hal_interrupt_restore(flags);return ok;
}
void process_event_notify(struct process_event *event) {
    KASSERT(event && hal_interrupts_enabled());process_event_notify_irq(event);
}
void process_event_notify_irq(struct process_event *event) {
    KASSERT(event);hal_interrupt_state_t flags=hal_interrupt_save();
    ++event->sequence;process_core_event_wake(&manager,(uint64_t)(uintptr_t)event);hal_interrupt_restore(flags);
}
void process_yield(void) {
    if (!manager.ready) return;
    KASSERT(hal_interrupts_enabled()); hal_interrupt_state_t flags = hal_interrupt_save();
    KASSERT(manager.tasks[manager.current].info.state == PROCESS_RUNNING);
    KASSERT(!manager.tasks[manager.current].preempt_depth);
    manager.tasks[manager.current].info.state = PROCESS_READY;
    schedule(); hal_interrupt_restore(flags);
}
void process_sleep(uint64_t ticks) {
    if (!ticks) { process_yield(); return; }
    KASSERT(manager.ready && ticks <= INT64_MAX);
    KASSERT(hal_interrupts_enabled()); hal_interrupt_state_t flags = hal_interrupt_save();
    KASSERT(process_core_block(&manager, PROCESS_BLOCK_SLEEP, ticks, hal_time_ticks()));
    schedule(); hal_interrupt_restore(flags);
}
bool process_kill(uint64_t pid, int status) {
    if (!manager.ready) return false;
    KASSERT(hal_interrupts_enabled()); hal_interrupt_state_t flags = hal_interrupt_save();
    bool result = pid != process_current_pid() && process_core_finish(&manager, pid, status);
    reap_stacks(); hal_interrupt_restore(flags); return result;
}
__attribute__((noreturn)) static void terminate_current(int status) {
    KASSERT(!manager.tasks[manager.current].preempt_depth);
    KASSERT(manager.ready && process_core_finish(&manager, process_current_pid(), status));
    schedule(); PANIC(ERR_PROCESS, "Processo encerrado voltou a executar.");
}
__attribute__((noreturn)) void process_exit(int status) {
    KASSERT(hal_interrupts_enabled()); hal_interrupt_disable(); terminate_current(status);
}
__attribute__((noreturn)) void thread_exit(int status) {
    KASSERT(hal_interrupts_enabled()); hal_interrupt_disable();
    KASSERT(!manager.tasks[manager.current].preempt_depth);
    KASSERT(manager.ready && thread_core_finish(&manager, thread_current_tid(), status));
    schedule(); PANIC(ERR_PROCESS, "Thread encerrada voltou a executar.");
}
bool process_wait(uint64_t child, int *status) {
    if (!manager.ready) return false;
    KASSERT(hal_interrupts_enabled()); hal_interrupt_state_t flags = hal_interrupt_save();
    for (;;) {
        int slot = process_core_find(&manager, child);
        if (slot < 0 || manager.processes[slot].system || child == process_current_pid() ||
                manager.processes[slot].info.parent != process_current_pid()) { hal_interrupt_restore(flags); return false; }
        if (manager.processes[slot].info.state == PROCESS_TERMINATED) break;
        KASSERT(process_core_block(&manager, PROCESS_BLOCK_WAIT, child, hal_time_ticks()));
        schedule();
    }
    reap_stacks(); KASSERT(process_resource_count(child) == 0);
    bool result = process_core_collect(&manager, child, status);
    hal_interrupt_restore(flags); return result;
}
bool thread_join(uint64_t tid, int *status) {
    if (!manager.ready) return false;
    KASSERT(hal_interrupts_enabled()); hal_interrupt_state_t flags = hal_interrupt_save();
    for (;;) {
        int slot = thread_core_find(&manager, tid);
        if (slot < 0 || (unsigned int)slot == manager.current || manager.tasks[slot].system ||
                manager.tasks[slot].info.pid != process_current_pid()) { hal_interrupt_restore(flags); return false; }
        if (manager.tasks[slot].info.state == PROCESS_TERMINATED) break;
        if (!process_core_block(&manager, PROCESS_BLOCK_JOIN, tid, hal_time_ticks())) { hal_interrupt_restore(flags); return false; }
        schedule();
    }
    reap_stacks(); bool result = thread_core_collect(&manager, tid, status);
    hal_interrupt_restore(flags); return result;
}
size_t process_snapshot(struct process_info *out, size_t capacity) {
    if (!out || !manager.ready) return 0;
    hal_interrupt_state_t flags = hal_interrupt_save(); size_t count = 0;
    for (unsigned int i = 0; i < PROCESS_MAX && count < capacity; ++i)
        if (manager.processes[i].used) {
            out[count] = manager.processes[i].info;
            out[count++].resources = process_resource_count(manager.processes[i].info.pid);
        }
    hal_interrupt_restore(flags); return count;
}
size_t thread_snapshot(struct thread_info *out, size_t capacity) {
    if (!out || !manager.ready) return 0;
    hal_interrupt_state_t flags = hal_interrupt_save(); size_t count = 0;
    for (unsigned int i = 0; i < THREAD_MAX && count < capacity; ++i)
        if (manager.tasks[i].info.state != PROCESS_UNUSED) out[count++] = manager.tasks[i].info;
    hal_interrupt_restore(flags); return count;
}

static void user_start(void *argument) {
    unsigned int slot = (unsigned int)(uintptr_t)argument;
    hal_interrupt_disable();
    KASSERT(slot < PROCESS_MAX && manager.processes[slot].info.pid == process_current_pid());
    struct process_control_block *p = &manager.processes[slot];
    KASSERT(p->space && hal_memory_space_ready(p->space) && p->info.user_mode);
    hal_context_user_enter(&p->user);
}
/* Chamado com preempcao desabilitada e IF=1, apos preparar o espaco inativo. */
static uint64_t publish_user(const char *name, unsigned int slot, struct address_space *space,
        uint64_t entry, uint64_t stack, uint64_t argument) {
    uint64_t pid = process_create(name, user_start, (void *)(uintptr_t)slot);
    hal_interrupt_state_t flags = hal_interrupt_save();
    if (pid) {
        KASSERT(process_core_find(&manager, pid) == (int)slot);
        struct process_control_block *p = &manager.processes[slot];
        p->space = space; p->info.user_mode = true;
        KASSERT(hal_context_user_initialize(&p->user, entry, stack, argument));
    } else if (hal_memory_space_ready(space)) KASSERT(address_space_destroy(space));
    hal_interrupt_restore(flags); return pid;
}
uint64_t process_create_user(const char *name, const void *image, size_t bytes, size_t entry_offset, uint64_t argument) {
    if (!manager.ready || !name || !*name || !image || !bytes || bytes > 65536 || entry_offset >= bytes) return 0;
    process_preempt_disable(); hal_interrupt_state_t flags = hal_interrupt_save();
    int slot = -1;
    for (unsigned int i = 1; i < PROCESS_MAX; ++i) if (!manager.processes[i].used) { slot = (int)i; break; }
    if (slot < 0) { hal_interrupt_restore(flags); process_preempt_enable(); return 0; }
    struct address_space *space = &user_spaces[slot];
    bool ok = address_space_create(space);
    for (size_t i = 0; ok && i < (bytes + HAL_PAGE_MASK) / HAL_PAGE_SIZE; ++i) ok = address_space_alloc(space, USER_CODE_BASE + i * HAL_PAGE_SIZE, VMM_EXEC) != 0;
    if (ok) ok = address_space_alloc(space, USER_DATA_BASE, VMM_WRITE) != 0;
    hal_virt_addr_t user_stack = 0;
    if (ok) ok = hal_context_user_stack_map(space, USER_STACK_BASE, 4, &user_stack);
    if (ok) ok = address_space_copy(space, USER_CODE_BASE, (void *)image, bytes, true);
    hal_interrupt_restore(flags);
    uint64_t pid = ok ? publish_user(name, (unsigned int)slot, space, USER_CODE_BASE + entry_offset, user_stack, argument) : 0;
    if (!ok && hal_memory_space_ready(space)) KASSERT(address_space_destroy(space));
    process_preempt_enable(); return pid;
}
uint64_t process_create_elf(const char *name, const void *image, size_t bytes, enum elf64_result *error) {
    if (error) *error = ELF64_ARGUMENT;
    if (!manager.ready || !name || !*name || !image) return 0;
    process_preempt_disable(); hal_interrupt_state_t flags = hal_interrupt_save();
    int slot = -1;
    for (unsigned int i = 1; i < PROCESS_MAX; ++i) if (!manager.processes[i].used) { slot = (int)i; break; }
    uint64_t pid = 0, entry = 0, stack = 0; struct hal_memory_context context;
    enum elf64_result result = ELF64_LIMIT;
    if (slot >= 0) {
        result = hal_memory_context_get(&context) ? elf64_build(&user_spaces[slot], &context, image, bytes, name, &entry, &stack) : ELF64_STATE;
    }
    hal_interrupt_restore(flags);
    if (result == ELF64_OK) {
        pid = publish_user(name, (unsigned int)slot, &user_spaces[slot], entry, stack, 0);
        if (!pid) result = ELF64_MEMORY;
    }
    if (error) *error = result;
    process_preempt_enable(); return pid;
}
static struct process_fault_record last_user_fault;
bool process_current_user_runtime(struct process_user_runtime *out) {
    int slot = process_core_find(&manager, process_current_pid());
    if (!out || slot < 0 || !manager.processes[slot].info.user_mode) return false;
    struct thread_control_block *t = &manager.tasks[manager.current];
    *out = (struct process_user_runtime){manager.processes[slot].space, t->stack, STACK_PAGES * HAL_PAGE_SIZE};
    return true;
}
bool process_user_fault(const struct hal_fault_info *fault) {
    if (!fault || !fault->from_user || fault->critical || !manager.ready) return false;
    struct process_user_runtime current; KASSERT(process_current_user_runtime(&current));
    uint64_t address = fault->address_valid ? fault->address : 0;
    last_user_fault = (struct process_fault_record){process_current_pid(), fault->code, fault->detail, address};
    log_warn("user", "Processo encerrado: PID=%llu vetor=%u erro=%p RIP=%p CR2=%p",
        (unsigned long long)process_current_pid(), (unsigned int)fault->code,
        (void *)(uintptr_t)fault->detail, (void *)(uintptr_t)fault->instruction_pointer, (void *)(uintptr_t)address);
    terminate_current(-(256 + (int)fault->code));
}
struct process_manager *process_debug_manager(void) { return &manager; }
int *process_debug_stack_budget(void) { return &fail_after; }
hal_virt_addr_t process_debug_stack_window(void) { return stack_window; }
const struct process_fault_record *process_debug_last_fault(void) { return &last_user_fault; }
