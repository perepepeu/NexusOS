#include <hal/time.h>
#include <arch/context.h>
#include <process_runtime.h>
#include <process_internal.h>
#include <interrupts.h>
#include <io.h>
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

enum { STACK_PAGES = PROCESS_STACK_PAGES, STACK_STRIDE = PROCESS_STACK_STRIDE };
#define manager (*process_debug_manager())
#define fail_after (*process_debug_stack_budget())
#define stack_window (process_debug_stack_window())
#define last_user_fault (*process_debug_last_fault())
extern unsigned int process_register_test(void);
extern const unsigned char user_valid_start[], user_valid_end[];
uint64_t process_user_demo(void) {
    return process_create_user("user-demo", user_valid_start, (uintptr_t)user_valid_end - (uintptr_t)user_valid_start, 0, 42);
}
void user_mode_selftest(void) {
    struct pmm_stats before, after; struct vmm_stats vb, va;
    pmm_get_stats(&before); vmm_get_stats(&vb);
    size_t bytes = (uintptr_t)user_valid_end - (uintptr_t)user_valid_start;
    KASSERT(!process_create_user("bad", user_valid_start, 0, 0, 0));
    fail_after = 0; KASSERT(!process_create_user("oom-stack", user_valid_start, bytes, 0, 0)); fail_after = -1;
    pmm_get_stats(&after);
    KASSERT(before.free_pages == after.free_pages && before.allocated_pages == after.allocated_pages);
    process_preempt_disable();
    uint64_t a = process_create_user("user-a", user_valid_start, bytes, 0, 17);
    uint64_t b = process_create_user("user-b", user_valid_start, bytes, 0, 29);
    KASSERT(a && b);
    struct address_space *sa = manager.processes[process_core_find(&manager, a)].space;
    struct address_space *sb = manager.processes[process_core_find(&manager, b)].space;
    struct vmm_mapping ma, mb;
    KASSERT(hal_memory_space_id(sa) != hal_memory_space_id(sb) && hal_memory_space_id(sa) != address_space_kernel_root());
    KASSERT(address_space_translate(sa, USER_DATA_BASE, &ma) && address_space_translate(sb, USER_DATA_BASE, &mb) && ma.physical != mb.physical);
    KASSERT(address_space_translate(sa, USER_CODE_BASE, &ma) && ma.flags == (VMM_USER | VMM_EXEC));
    KASSERT(address_space_translate(sa, (uintptr_t)user_mode_selftest, &ma) && !(ma.flags & VMM_USER));
    process_preempt_enable();
    int status; KASSERT(process_wait(a, &status) && status == 17);
    KASSERT(process_wait(b, &status) && status == 29);
    pmm_get_stats(&after); vmm_get_stats(&va);
    KASSERT(before.free_pages == after.free_pages && before.allocated_pages == after.allocated_pages &&
        vb.mapped_pages == va.mapped_pages && vb.table_pages == va.table_pages);
    log_info("test", "Ring 3: CPL/IOPL, TSS, CR3 privados, dados isolados, PIT, INT80 e limpeza OK.");
}

#define DECLARE_PROBE(name) extern const unsigned char user_probe_##name##_start[], user_probe_##name##_end[]
DECLARE_PROBE(read); DECLARE_PROBE(write); DECLARE_PROBE(execute); DECLARE_PROBE(textwrite); DECLARE_PROBE(nx);
DECLARE_PROBE(cli); DECLARE_PROBE(halt); DECLARE_PROBE(port); DECLARE_PROBE(intgate); DECLARE_PROBE(divide);
DECLARE_PROBE(opcode); DECLARE_PROBE(fpu); DECLARE_PROBE(syscall); DECLARE_PROBE(cr3); DECLARE_PROBE(msr);
DECLARE_PROBE(iret); DECLARE_PROBE(badstack);
DECLARE_PROBE(badreturn); DECLARE_PROBE(badirq);
#undef DECLARE_PROBE
static volatile uint64_t kernel_secret = 0x53a9bc71de402816ull;
void user_mode_fault_selftest(void) {
    struct pmm_stats before, after; struct vmm_stats vb, va;
    pmm_get_stats(&before); vmm_get_stats(&vb);
    struct hal_memory_context context; KASSERT(hal_memory_context_get(&context));
    uint64_t hhdm = (uintptr_t)context.ops.access(context.context, context.kernel_space);
    struct probe { const char *name; const unsigned char *start, *end; uint64_t argument, vector, error, cr2; };
#define PROBE(label, image, arg, vec, err, fault) { label, user_probe_##image##_start, user_probe_##image##_end, arg, vec, err, fault }
    const struct probe probes[] = {
        PROBE("kernel-read", read, (uintptr_t)&kernel_secret, 14, 5, (uintptr_t)&kernel_secret),
        PROBE("kernel-write", write, (uintptr_t)&kernel_secret, 14, 7, (uintptr_t)&kernel_secret),
        PROBE("hhdm-read", read, hhdm, 14, 5, hhdm),
        PROBE("hhdm-write", write, hhdm, 14, 7, hhdm),
        PROBE("kernel-exec", execute, (uintptr_t)user_mode_selftest, 14, 21, (uintptr_t)user_mode_selftest),
        PROBE("code-write", textwrite, 0, 14, 7, USER_CODE_BASE),
        PROBE("data-nx", nx, 0, 14, 21, USER_DATA_BASE),
        PROBE("null", read, 0, 14, 4, 0),
        PROBE("stack-low", read, USER_STACK_BASE - 4096, 14, 4, USER_STACK_BASE - 4096),
        PROBE("stack-high", read, USER_STACK_TOP, 14, 4, USER_STACK_TOP),
        PROBE("stack-nx", execute, USER_STACK_BASE, 14, 21, USER_STACK_BASE),
        PROBE("cli", cli, 0, 13, 0, 0), PROBE("hlt", halt, 0, 13, 0, 0),
        PROBE("port", port, 0, 13, 0, 0), PROBE("int-gate", intgate, 0, 13, 2, 0),
        PROBE("divide", divide, 0, 0, 0, 0), PROBE("opcode-df", opcode, 0, 6, 0, 0),
        PROBE("fpu", fpu, 0, 7, 0, 0), PROBE("syscall", syscall, 0, 6, 0, 0),
        PROBE("cr3", cr3, 0, 13, 0, 0), PROBE("msr", msr, 0, 13, 0, 0),
        PROBE("iret-ring0", iret, 0, 13, 8, 0), PROBE("invalid-rsp", badstack, 0, 6, 0, 0),
        PROBE("invalid-rsp-return", badreturn, 0, 13, 0, 0), PROBE("invalid-rsp-irq", badirq, 0, 13, 0, 0),
    };
#undef PROBE
    for (size_t i = 0; i < sizeof probes / sizeof *probes; ++i) {
        const struct probe *p = &probes[i];
        uint64_t pid = process_create_user(p->name, p->start, (uintptr_t)p->end - (uintptr_t)p->start, 0, p->argument);
        int status; KASSERT(pid && process_wait(pid, &status));
        KASSERT(status == -(256 + (int)p->vector));
        KASSERT(last_user_fault.pid == pid && last_user_fault.vector == p->vector && last_user_fault.error == p->error);
        KASSERT(p->vector != 14 || last_user_fault.cr2 == p->cr2);
        KASSERT(kernel_secret == 0x53a9bc71de402816ull);
        pmm_get_stats(&after); vmm_get_stats(&va);
        KASSERT(before.free_pages == after.free_pages && before.allocated_pages == after.allocated_pages &&
            vb.mapped_pages == va.mapped_pages && vb.table_pages == va.table_pages);
        log_info("test", "User fault: %s vetor=%u erro=%p OK; recursos restaurados.", p->name,
            (unsigned int)p->vector, (void *)(uintptr_t)p->error);
    }
    /* Uma pagina privada da vitima nao pode ser lida por outro PID. */
    process_preempt_disable();
    uint64_t victim = process_create_user("victim", user_valid_start, (uintptr_t)user_valid_end - (uintptr_t)user_valid_start, 0, 17);
    KASSERT(victim);
    struct address_space *space = manager.processes[process_core_find(&manager, victim)].space;
    KASSERT(address_space_alloc(space, 0xa00000, VMM_WRITE));
    uint64_t secret = kernel_secret; KASSERT(address_space_copy(space, 0xa00000, &secret, sizeof secret, true));
    uint64_t attacker = process_create_user("attacker", user_probe_read_start,
        (uintptr_t)user_probe_read_end - (uintptr_t)user_probe_read_start, 0, 0xa00000);
    KASSERT(attacker); process_preempt_enable();
    int status; KASSERT(process_wait(attacker, &status) && status == -270);
    KASSERT(last_user_fault.pid == attacker && last_user_fault.vector == 14 && last_user_fault.error == 4 && last_user_fault.cr2 == 0xa00000);
    KASSERT(process_wait(victim, &status) && status == 17);
    pmm_get_stats(&after); vmm_get_stats(&va);
    KASSERT(before.free_pages == after.free_pages && before.allocated_pages == after.allocated_pages &&
        vb.mapped_pages == va.mapped_pages && vb.table_pages == va.table_pages);
    log_info("test", "User faults: 26 tentativas bloqueadas, vitima preservada, kernel ativo e memoria restaurada OK.");
}

static void elf_memory_same(const struct pmm_stats *before, const struct vmm_stats *vb) {
    struct pmm_stats after; struct vmm_stats va;
    pmm_get_stats(&after); vmm_get_stats(&va);
    KASSERT(before->free_pages == after.free_pages && before->allocated_pages == after.allocated_pages &&
        vb->mapped_pages == va.mapped_pages && vb->table_pages == va.table_pages);
}
static void elf_reject(const void *image, size_t bytes, enum elf64_result expected) {
    struct pmm_stats before; struct vmm_stats vb;
    pmm_get_stats(&before); vmm_get_stats(&vb); uint64_t next = manager.next_pid;
    enum elf64_result error;
    KASSERT(!process_create_elf("invalid-elf", image, bytes, &error) && error == expected && manager.next_pid == next);
    elf_memory_same(&before, &vb);
}
void elf_process_selftest(void) {
    struct pmm_stats before; struct vmm_stats vb;
    pmm_get_stats(&before); vmm_get_stats(&vb);
    const struct boot_program *a = programs_find("alpha"), *b = programs_find("beta");
    KASSERT(a && b && a->validation == ELF64_OK && b->validation == ELF64_OK && a->image != b->image);
    unsigned char *copy = kmalloc(a->bytes); KASSERT(copy);
    for (size_t i = 0; i < a->bytes; ++i) copy[i] = ((const unsigned char *)a->image)[i];
    struct elf64_header *h = (void *)copy, saved = *h;
    struct elf64_phdr *ph = (void *)(copy + h->phoff), saved_ph = *ph;
    h->ident[0] = 0; elf_reject(copy, a->bytes, ELF64_HEADER); *h = saved;
    h->machine = 3; elf_reject(copy, a->bytes, ELF64_UNSUPPORTED); *h = saved;
    h->machine = 183; elf_reject(copy, a->bytes, ELF64_UNSUPPORTED); *h = saved;
    h->machine = 243; elf_reject(copy, a->bytes, ELF64_UNSUPPORTED); *h = saved;
    h->flags = 1; elf_reject(copy, a->bytes, ELF64_UNSUPPORTED); *h = saved;
    h->phoff = UINT64_MAX; elf_reject(copy, a->bytes, ELF64_TRUNCATED); *h = saved;
    ph->flags = 7; elf_reject(copy, a->bytes, ELF64_PERMISSIONS); *ph = saved_ph;
    ph->vaddr = 0xffffffff80000000ull; elf_reject(copy, a->bytes, ELF64_SEGMENT); *ph = saved_ph;
    h->entry = 0x600000; elf_reject(copy, a->bytes, ELF64_ENTRY); *h = saved;
    ph->memsz = 61 * 4096; elf_reject(copy, a->bytes, ELF64_LIMIT); *ph = saved_ph;
    elf_reject(copy, 63, ELF64_TRUNCATED);
    kfree(copy); elf_memory_same(&before, &vb);
    enum elf64_result error; uint64_t next = manager.next_pid;
    fail_after = 0;
    KASSERT(!process_create_elf(a->name, a->image, a->bytes, &error) && error == ELF64_MEMORY);
    fail_after = -1; KASSERT(manager.next_pid == next); elf_memory_same(&before, &vb);
    log_info("test", "ELF: arquivos invalidos sem PID, limites e rollback de pilha kernel OK.");
    process_preempt_disable();
    uint64_t pa = process_create_elf(a->name, a->image, a->bytes, &error);
    uint64_t pb = process_create_elf(b->name, b->image, b->bytes, &error);
    KASSERT(pa && pb && pa != pb);
    struct process_control_block *ca = &manager.processes[process_core_find(&manager, pa)];
    struct process_control_block *cb = &manager.processes[process_core_find(&manager, pb)];
    KASSERT(hal_memory_space_id(ca->space) != hal_memory_space_id(cb->space) && hal_memory_space_id(ca->space) != address_space_kernel_root());
    KASSERT(ca->user.entry == a->entry && cb->user.entry == b->entry && a->entry != USER_CODE_BASE && !(ca->user.stack & 15));
    struct vmm_mapping ma, mb;
    const uint64_t virtuals[] = {0x401000, 0x403000, 0x600000, USER_STACK_BASE};
    const unsigned int permissions[] = {VMM_USER | VMM_EXEC, VMM_USER, VMM_USER | VMM_WRITE, VMM_USER | VMM_WRITE};
    for (size_t i = 0; i < sizeof virtuals / sizeof *virtuals; ++i) {
        KASSERT(address_space_translate(ca->space, virtuals[i], &ma) && address_space_translate(cb->space, virtuals[i], &mb));
        KASSERT(ma.flags == permissions[i] && mb.flags == permissions[i] && ma.physical != mb.physical);
    }
    KASSERT(!address_space_translate(ca->space, USER_CODE_BASE, &ma));
    KASSERT(address_space_translate(ca->space, (uintptr_t)a->image, &ma) && !(ma.flags & VMM_USER));
    uint64_t da, db;
    KASSERT(address_space_copy(ca->space, 0x600000, &da, sizeof da, false) && da == 0xa1a2a3a4a5a6a7a8ull);
    KASSERT(address_space_copy(cb->space, 0x600000, &db, sizeof db, false) && db == 0xb1b2b3b4b5b6b7b8ull);
    process_preempt_enable();
    int status; KASSERT(process_wait(pa, &status) && status == 0); KASSERT(process_wait(pb, &status) && status == 0);
    elf_memory_same(&before, &vb);
    log_info("test", "ELF: dois arquivos, CR3/frames privados, RX/RO/RW-NX, argv/auxv, BSS e exit OK.");
    /* ELF sintetico com tres PT_LOAD: permite provar as permissoes na CPU. */
    unsigned char *fixture = kcalloc(1, 0x2000); KASSERT(fixture);
    h = (void *)fixture;
    *h = (struct elf64_header){.ident = {0x7f,'E','L','F',2,1,1}, .type = 2, .machine = 62,
        .version = 1, .entry = 0x401000, .phoff = 64, .ehsize = 64, .phentsize = 56, .phnum = 3};
    ph = (void *)(fixture + 64);
    ph[0] = (struct elf64_phdr){.type = 1, .flags = 5, .offset = 0x1000, .vaddr = 0x401000, .align = 4096};
    ph[1] = (struct elf64_phdr){.type = 1, .flags = 4, .offset = 0x2000, .vaddr = 0x403000, .memsz = 4096, .align = 4096};
    ph[2] = (struct elf64_phdr){.type = 1, .flags = 6, .offset = 0x2000, .vaddr = 0x600000, .memsz = 4096, .align = 4096};
    struct elf_probe { const char *name; const unsigned char *start, *end; uint64_t target, error; };
#define ELF_PROBE(label, image, target_va, expected) {label, user_probe_##image##_start, user_probe_##image##_end, target_va, expected}
    const struct elf_probe probes[] = {
        ELF_PROBE("text-write", write, 0x401000, 7), ELF_PROBE("ro-write", write, 0x403000, 7),
        ELF_PROBE("data-nx", execute, 0x600000, 21), ELF_PROBE("ro-nx", execute, 0x403000, 21),
        ELF_PROBE("stack-nx", execute, USER_STACK_BASE, 21), ELF_PROBE("kernel-read", read, (uintptr_t)&kernel_secret, 5),
        ELF_PROBE("null", read, 0, 4), ELF_PROBE("stack-low", read, USER_STACK_BASE - 4096, 4),
        ELF_PROBE("stack-high", read, USER_STACK_TOP, 4),
    };
#undef ELF_PROBE
    struct pmm_stats probe_base; struct vmm_stats probe_maps;
    pmm_get_stats(&probe_base); vmm_get_stats(&probe_maps);
    for (size_t i = 0; i < sizeof probes / sizeof *probes; ++i) {
        const struct elf_probe *p = &probes[i]; size_t length = (uintptr_t)p->end - (uintptr_t)p->start;
        KASSERT(length < 128);
        fixture[0x1000] = 0x48; fixture[0x1001] = 0xbf; /* movabs rdi,target */
        for (unsigned int j = 0; j < 8; ++j) fixture[0x1002 + j] = (unsigned char)(p->target >> (j * 8));
        for (size_t j = 0; j < length; ++j) fixture[0x100a + j] = p->start[j];
        ph[0].filesz = ph[0].memsz = 10 + length;
        uint64_t pid = process_create_elf(p->name, fixture, 0x2000, &error);
        KASSERT(pid && process_wait(pid, &status) && status == -270);
        KASSERT(last_user_fault.pid == pid && last_user_fault.vector == 14 &&
            last_user_fault.error == p->error && last_user_fault.cr2 == p->target);
        KASSERT(kernel_secret == 0x53a9bc71de402816ull);
        elf_memory_same(&probe_base, &probe_maps);
        log_info("test", "ELF fault: %s erro=%p OK; recursos restaurados.", p->name, (void *)(uintptr_t)p->error);
    }
    kfree(fixture); elf_memory_same(&before, &vb);
    log_info("test", "ELF: 9 protecoes na CPU, kernel ativo e memoria restaurada OK.");
    log_info("test", "HAL executavel: arquitetura validada, argv/auxv e entrada preservados OK.");
}

void process_diagnostic_selftest(void) {
    const struct boot_program *a = programs_find("alpha"), *b = programs_find("beta"), *fault = programs_find("fault");
    KASSERT(a && b && fault && fault->validation == ELF64_OK);
    struct pmm_stats before; struct vmm_stats vb; struct heap_stats hb, ha;
    pmm_get_stats(&before); vmm_get_stats(&vb); heap_get_stats(&hb);
    struct process_info processes[PROCESS_MAX]; struct thread_info threads[THREAD_MAX];
    size_t pcbs = process_snapshot(processes, PROCESS_MAX), tcbs = thread_snapshot(threads, THREAD_MAX);
    for (unsigned int cycle = 1; cycle <= 3; ++cycle) {
        process_preempt_disable();
        uint64_t survivor = process_create_elf(b->name, b->image, b->bytes, 0);
        uint64_t bad = process_create_elf(fault->name, fault->image, fault->bytes, 0);
        KASSERT(survivor && bad); process_preempt_enable();
        int status; KASSERT(process_wait(bad, &status) && status == -270);
        KASSERT(last_user_fault.pid == bad && last_user_fault.vector == 14 && last_user_fault.error == 4 && !last_user_fault.cr2);
        int slot = process_core_find(&manager, survivor);
        KASSERT(slot >= 0 && manager.processes[slot].info.state != PROCESS_TERMINATED);
        uint64_t recovery = process_create_elf(a->name, a->image, a->bytes, 0); KASSERT(recovery && recovery != bad);
        KASSERT(process_wait(survivor, &status) && status == 0);
        KASSERT(process_wait(recovery, &status) && status == 0);
        elf_memory_same(&before, &vb);
        uint64_t victim = process_create_elf(a->name, a->image, a->bytes, 0); KASSERT(victim);
        bool blocked = false;
        for (unsigned int i = 0; i < 100 && !blocked; ++i) {
            uint64_t flags = irq_save(); slot = process_core_find(&manager, victim);
            blocked = slot >= 0 && manager.processes[slot].info.state == PROCESS_BLOCKED &&
                manager.processes[slot].info.blocked_on == PROCESS_BLOCK_SLEEP;
            irq_restore(flags); if (!blocked) process_sleep(1);
        }
        KASSERT(blocked && process_kill(victim, -9));
        KASSERT(process_wait(victim, &status) && status == -9);
        elf_memory_same(&before, &vb); heap_get_stats(&ha); heap_check();
        KASSERT(hb.allocations == ha.allocations && hb.mapped_bytes == ha.mapped_bytes &&
            hb.requested_bytes == ha.requested_bytes && hb.arenas == ha.arenas);
        KASSERT(process_snapshot(processes, PROCESS_MAX) == pcbs && thread_snapshot(threads, THREAD_MAX) == tcbs);
        log_info("test", "Diagnostico: ciclo=%u fault=-270 sobrevivente=0 recuperacao=0 kill=-9 memoria=OK", cycle);
    }
    log_info("test", "Diagnostico: 3 ciclos de fault/recuperacao/kill sem vazamentos OK.");
}

static volatile bool syscall_test_finished;
static uint64_t syscall_test_pid;
static volatile unsigned int syscall_sleep_observed;
static volatile unsigned int syscall_input_observed;
static void syscall_witness(void *argument) {
    (void)argument;
    bool was_input = false;
    while (!syscall_test_finished) {
        uint64_t flags = irq_save();
        int pcb = process_core_find(&manager, syscall_test_pid);
        if (pcb >= 0 && manager.processes[pcb].info.state == PROCESS_BLOCKED &&
                manager.processes[pcb].info.blocked_on == PROCESS_BLOCK_SLEEP) ++syscall_sleep_observed;
        bool input = pcb >= 0 && manager.processes[pcb].info.state == PROCESS_BLOCKED &&
            manager.processes[pcb].info.blocked_on == PROCESS_BLOCK_INPUT;
        bool report = input && !was_input;
        if (report) ++syscall_input_observed;
        was_input = input;
        irq_restore(flags);
        if (report) log_info("test", "Sys_read bloqueado: fase=%u; PIT e tarefa testemunha ativos.", syscall_input_observed);
        process_sleep(1);
    }
}
extern const unsigned char user_syscalls_start[], user_syscalls_end[];
extern const unsigned char user_read_start[], user_read_end[];
uint64_t process_user_io_demo(void) {
    return process_create_user("sysdemo", user_read_start, (uintptr_t)user_read_end - (uintptr_t)user_read_start, 0, 0);
}
static void syscall_run_test(bool reader) {
    struct pmm_stats before, after; struct vmm_stats vb, va;
    pmm_get_stats(&before); vmm_get_stats(&vb);
    syscall_test_finished = false; syscall_sleep_observed = syscall_input_observed = 0;
    process_preempt_disable();
    const unsigned char *image = reader ? user_read_start : user_syscalls_start;
    const unsigned char *end = reader ? user_read_end : user_syscalls_end;
    syscall_test_pid = process_create_user(reader ? "sysread" : "syscalls", image,
        (uintptr_t)end - (uintptr_t)image, 0, reader ? 1 : (uintptr_t)&kernel_secret);
    uint64_t witness = process_create("syscall-witness", syscall_witness, 0);
    KASSERT(syscall_test_pid && witness); process_preempt_enable();
    int status; KASSERT(process_wait(syscall_test_pid, &status));
    log_info("test", "Programa de syscalls: status=%u", (unsigned int)status);
    KASSERT(status == 0 && syscall_sleep_observed && kernel_secret == 0x53a9bc71de402816ull);
    KASSERT(!reader || syscall_input_observed == 2);
    syscall_test_finished = true; KASSERT(process_wait(witness, &status) && status == 0);
    if (reader) {
        uint64_t blocked = process_create_user("read-kill", user_read_start,
            (uintptr_t)user_read_end - (uintptr_t)user_read_start, 0, 2);
        KASSERT(blocked); bool sleeping = false;
        for (unsigned int i = 0; i < 100 && !sleeping; ++i) {
            uint64_t flags = irq_save(); int slot = process_core_find(&manager, blocked);
            sleeping = slot >= 0 && manager.processes[slot].info.state == PROCESS_BLOCKED &&
                manager.processes[slot].info.blocked_on == PROCESS_BLOCK_INPUT;
            irq_restore(flags); if (!sleeping) process_sleep(1);
        }
        KASSERT(sleeping && process_kill(blocked, -9));
        KASSERT(process_wait(blocked, &status) && status == -9);
        log_info("test", "Sys_read: encerramento durante INPUT e limpeza de recursos OK.");
    }
    pmm_get_stats(&after); vmm_get_stats(&va);
    KASSERT(before.free_pages == after.free_pages && before.allocated_pages == after.allocated_pages &&
        vb.mapped_pages == va.mapped_pages && vb.table_pages == va.table_pages);
    if (reader) log_info("test", "Sys_read: buffers RW, teclas PS/2, leituras curtas, bloqueio/despertar e limpeza OK.");
    else log_info("test", "Syscalls: programa C CPL3, write, exit/getpid/yield, sleep bloqueante, GPRs/flags e buffers OK.");
    log_info("test", "HAL ABI: despacho generico, INT80 e copias de usuario OK.");
}
void syscall_selftest(void) { syscall_run_test(false); }
void syscall_read_selftest(void) { syscall_run_test(true); }

static volatile unsigned int order[12], order_count;
static void test_worker(void *argument) {
    uintptr_t value = (uintptr_t)argument;
    volatile uint64_t local = 0x123456789abcdef0ull ^ value;
    for (unsigned int i = 0; i < 3; ++i) {
        uint64_t flags = irq_save();
        KASSERT(order_count < 12); order[order_count++] = (unsigned int)value;
        irq_restore(flags);
        process_yield();
        KASSERT(local == (0x123456789abcdef0ull ^ value));
    }
    KASSERT(process_register_test());
    process_exit((int)value);
}
static void sleep_worker(void *argument) { (void)argument; for (;;) process_sleep(100); }
static volatile unsigned int thread_mask;
static uint64_t group_pid;
static unsigned char *group_buffer;
static void group_worker(void *argument) {
    KASSERT(process_current_pid() == group_pid && thread_current_tid() != 0);
    if ((uintptr_t)argument == 4) KASSERT(group_buffer && group_buffer[0] == 0xa5);
    process_sleep(2);
    __atomic_fetch_or(&thread_mask, (unsigned int)(uintptr_t)argument, __ATOMIC_RELAXED);
    if ((uintptr_t)argument == 1) thread_exit(11);
}
static void group_entry(void *argument) {
    (void)argument; group_pid = process_current_pid();
    group_buffer = kmalloc(64); KASSERT(group_buffer); group_buffer[0] = 0xa5;
    uint64_t a = thread_create("thread-a", group_worker, (void *)1);
    uint64_t b = thread_create("thread-b", group_worker, (void *)2);
    KASSERT(a && b && a != b && a != thread_current_tid());
    int status;
    KASSERT(!thread_join(thread_current_tid(), 0));
    KASSERT(thread_join(a, &status) && status == 11);
    KASSERT(thread_join(b, &status) && status == 0 && !thread_join(b, 0));
    KASSERT(thread_create("survivor", group_worker, (void *)4));
    /* Retorno termina apenas esta thread; survivor mantem o PCB vivo. */
}
static unsigned int custom_releases;
static unsigned char *transferred;
static volatile bool resources_ready;
static void resource_cleanup(void *pointer) { KASSERT(pointer == &custom_releases); ++custom_releases; }
static void resource_worker(void *argument) {
    unsigned char *buffer = kmalloc(31), *zero = kcalloc(257, 3);
    KASSERT(buffer && zero);
    for (size_t i = 0; i < 771; ++i) KASSERT(zero[i] == 0);
    for (size_t i = 0; i < 31; ++i) buffer[i] = (unsigned char)i;
    unsigned char *grown = krealloc(buffer, 8193); KASSERT(grown); buffer = grown;
    KASSERT(!krealloc(buffer, SIZE_MAX));
    for (size_t i = 0; i < 31; ++i) KASSERT(buffer[i] == i);
    kfree(zero);
    uint64_t pages = process_alloc_pages(3, 4); KASSERT(pages && pmm_page_allocated(pages));
    KASSERT(process_resource_release((void *)(uintptr_t)pages));
    KASSERT(!process_resource_release((void *)(uintptr_t)pages));
    KASSERT(process_alloc_pages(5, 1));
    unsigned char *mapping = process_map_pages(3, VMM_WRITE); KASSERT(mapping);
    KASSERT(mapping[0] == 0 && mapping[12287] == 0); mapping[12287] = 0x5a;
    KASSERT(!process_map_pages(1, VMM_WRITE | VMM_EXEC));
    KASSERT(!process_map_pages(SIZE_MAX, VMM_WRITE));
    KASSERT(process_resource_attach(&custom_releases, resource_cleanup));
    KASSERT(!process_resource_attach(&custom_releases, resource_cleanup));
    KASSERT(process_resource_release(&custom_releases));
    KASSERT(process_resource_attach(&custom_releases, resource_cleanup));
    KASSERT(!process_resource_transfer(buffer, UINT64_MAX));
    KASSERT(process_resource_transfer(buffer, 1)); transferred = buffer;
    if (argument) KASSERT(thread_create("owned-sibling", sleep_worker, 0));
    __atomic_store_n(&resources_ready, true, __ATOMIC_RELEASE);
    if (argument) for (;;) process_sleep(100);
    /* Nenhum free explicito: recursos restantes pertencem ao PCB. */
}
static void resource_limit_worker(void *argument) {
    (void)argument;
    for (unsigned int i = 0; i < 256; ++i) KASSERT(kmalloc(16));
    KASSERT(process_resource_count(process_current_pid()) == 256);
    KASSERT(!kmalloc(16) && !process_alloc_pages(1, 1) && !process_map_pages(1, VMM_WRITE));
}
static void guard_worker(void *argument) {
    uint64_t address = (uintptr_t)argument;
    log_info("test", "Pilha de processo: guarda em %p PID=%llu", (void *)(uintptr_t)address,
        (unsigned long long)process_current_pid());
    __asm__ volatile ("movb $1, (%0)" : : "r"(address) : "memory");
    PANIC(ERR_SELFTEST, "Guarda da pilha deveria gerar page fault.");
}
void process_selftest(bool guard_fault) {
    if (guard_fault) {
        int slot = process_core_free_slot(&manager);
        uint64_t pid = process_create("guard-fault", guard_worker, (void *)(uintptr_t)(stack_window + (unsigned int)slot * STACK_STRIDE));
        KASSERT(pid && process_wait(pid, 0));
        PANIC(ERR_SELFTEST, "Processo de teste nao gerou page fault.");
    }
    struct pmm_stats pb, pa; struct vmm_stats vb, va;
    pmm_get_stats(&pb); vmm_get_stats(&vb);
    fail_after = 2; KASSERT(!process_create("oom", sleep_worker, 0)); fail_after = -1;
    pmm_get_stats(&pa); vmm_get_stats(&va);
    KASSERT(pb.free_pages == pa.free_pages && vb.mapped_pages == va.mapped_pages && vb.table_pages == va.table_pages);
    order_count = 0;
    process_preempt_disable(); /* Inspeciona pilhas antes de permitir a execucao dos workers. */
    uint64_t a = process_create("worker-a", test_worker, (void *)1);
    uint64_t b = process_create("worker-b", test_worker, (void *)2);
    KASSERT(a && b && a != b);
    struct vmm_mapping mapping;
    int slot = -1;
    for (unsigned int i = 0; i < THREAD_MAX; ++i) if (manager.tasks[i].info.pid == a) { slot = (int)i; break; }
    KASSERT(slot > 0);
    KASSERT(!vmm_translate(manager.tasks[slot].stack - 4096, &mapping));
    KASSERT(!vmm_translate(manager.tasks[slot].stack + STACK_PAGES * 4096, &mapping));
    KASSERT(vmm_translate(manager.tasks[slot].stack, &mapping) && mapping.flags == VMM_WRITE);
    process_preempt_enable();
    int status;
    KASSERT(process_wait(a, &status) && status == 1);
    KASSERT(process_wait(b, &status) && status == 2);
    KASSERT(order_count == 6);
    unsigned int seen_a = 0, seen_b = 0;
    for (unsigned int i = 0; i < 6; ++i) { seen_a += order[i] == 1; seen_b += order[i] == 2; }
    KASSERT(seen_a == 3 && seen_b == 3);
    KASSERT(!process_wait(a, &status) && !process_kill(1, -9));
    a = process_create("sleep-kill", sleep_worker, 0); KASSERT(a);
    process_yield();
    KASSERT(process_kill(a, -9) && !process_kill(a, -9));
    KASSERT(process_wait(a, &status) && status == -9);
    thread_mask = 0;
    a = process_create("thread-group", group_entry, 0); KASSERT(a);
    KASSERT(process_wait(a, &status) && status == 0 && thread_mask == 7);
    log_info("test", "Threads: TIDs distintos, PID compartilhado, join e ultima thread OK.");
    custom_releases = 0;
    for (unsigned int mode = 0; mode < 2; ++mode) {
        resources_ready = false; transferred = 0;
        a = process_create("owned-resources", resource_worker, (void *)(uintptr_t)mode); KASSERT(a);
        if (mode) {
            while (!__atomic_load_n(&resources_ready, __ATOMIC_ACQUIRE)) process_yield();
            KASSERT(process_kill(a, -9));
        }
        KASSERT(process_wait(a, &status) && status == (mode ? -9 : 0));
        KASSERT(process_resource_count(a) == 0 && transferred);
        for (unsigned int i = 0; i < 31; ++i) KASSERT(transferred[i] == i);
        kfree(transferred);
    }
    KASSERT(custom_releases == 4);
    a = process_create("resource-limit", resource_limit_worker, 0); KASSERT(a && process_wait(a, 0));
    KASSERT(!process_resource_count(a));
    log_info("test", "Recursos: heap automatico, paginas, mapas, destrutores, transferencia, kill e OOM OK.");
    uint64_t start = hal_time_ticks(); process_sleep(2); KASSERT(hal_time_ticks() - start >= 2);
    pmm_get_stats(&pa); vmm_get_stats(&va);
    KASSERT(pb.free_pages == pa.free_pages && pb.allocated_pages == pa.allocated_pages &&
        vb.mapped_pages == va.mapped_pages && vb.table_pages == va.table_pages);
    struct process_info list[PROCESS_MAX];
    KASSERT(process_snapshot(list, PROCESS_MAX) == 2 && list[0].pid == 1 && list[1].pid == 0);
    KASSERT(list[1].cpu_ticks > 0 && !process_kill(0, -9));
    log_info("test", "Idle: PID/TID 0, pilha propria, HLT, despertar e protecao OK.");
    log_info("test", "Processos: contexto, round-robin, sono, wait, kill, guardas e limpeza OK.");
    log_info("test", "HAL contexto: pilhas, troca opaca, bloqueio e limpeza OK.");
}

volatile uint64_t scheduler_probe_a, scheduler_probe_b;
volatile unsigned char scheduler_probe_stop;
extern unsigned int process_preempt_register_test(uintptr_t second);
static void preempt_spin(void *argument) { KASSERT(process_preempt_register_test((uintptr_t)argument)); }
static void spin_ticks(uint64_t ticks) {
    uint64_t start = hal_time_ticks();
    while (hal_time_ticks() - start < ticks) hal_cpu_relax();
}
static void concurrent_memory(void *argument) {
    uintptr_t value = (uintptr_t)argument;
    for (unsigned int i = 0; i < 24; ++i) {
        unsigned char *data = kmalloc(2057); KASSERT(data);
        for (unsigned int j = 0; j < 2057; ++j) data[j] = (unsigned char)(j ^ i ^ value);
        unsigned char *grown = krealloc(data, 4103); KASSERT(grown); data = grown;
        for (unsigned int j = 0; j < 2057; ++j) KASSERT(data[j] == (unsigned char)(j ^ i ^ value));
        void *map = process_map_pages(1, VMM_WRITE); KASSERT(map);
        *(volatile uint64_t *)map = value + i;
        if (!(i % 8)) spin_ticks(SCHEDULER_QUANTUM_TICKS + 1);
        KASSERT(*(volatile uint64_t *)map == value + i);
        KASSERT(process_resource_release(map)); kfree(data);
    }
    log_info("test", "Concorrencia de memoria: worker=%u OK.", (unsigned int)value);
}
void scheduler_selftest(void) {
    struct pmm_stats pb, pa; struct vmm_stats vb, va; struct heap_stats hb, ha;
    pmm_get_stats(&pb); vmm_get_stats(&vb); heap_get_stats(&hb);
    scheduler_probe_a = scheduler_probe_b = scheduler_probe_stop = 0;
    process_preempt_disable(); process_preempt_disable();
    struct scheduler_info before, after; scheduler_snapshot(&before);
    uint64_t a = process_create("cpu-a", preempt_spin, 0), b = process_create("cpu-b", preempt_spin, (void *)1);
    KASSERT(a && b);
    spin_ticks(SCHEDULER_QUANTUM_TICKS * 2 + 1);
    KASSERT(!scheduler_probe_a && !scheduler_probe_b);
    process_preempt_enable(); spin_ticks(SCHEDULER_QUANTUM_TICKS + 1);
    KASSERT(!scheduler_probe_a && !scheduler_probe_b);
    scheduler_snapshot(&after); KASSERT(after.preemptions == before.preemptions && after.deferred_ticks > before.deferred_ticks);
    process_preempt_enable(); /* A troca pendente acontece antes deste retorno. */
    spin_ticks(SCHEDULER_QUANTUM_TICKS * 4);
    KASSERT(scheduler_probe_a && scheduler_probe_b);
    struct thread_info threads[THREAD_MAX]; size_t count = thread_snapshot(threads, THREAD_MAX);
    uint64_t tid = 0;
    for (size_t i = 0; i < count; ++i) if (threads[i].pid == a) tid = threads[i].tid;
    KASSERT(tid && thread_suspend(tid) && !thread_suspend(tid));
    uint64_t stopped = scheduler_probe_a, moving = scheduler_probe_b;
    spin_ticks(SCHEDULER_QUANTUM_TICKS * 3);
    KASSERT(scheduler_probe_a == stopped && scheduler_probe_b > moving);
    KASSERT(thread_resume(tid) && !thread_resume(tid)); spin_ticks(SCHEDULER_QUANTUM_TICKS * 4);
    KASSERT(scheduler_probe_a > stopped);
    __atomic_store_n(&scheduler_probe_stop, 1, __ATOMIC_RELEASE);
    int status; KASSERT(process_wait(a, &status) && status == 0 && process_wait(b, &status) && status == 0);
    scheduler_snapshot(&after); KASSERT(after.preemptions >= before.preemptions + 6);
    KASSERT(!thread_suspend(0) && !thread_suspend(1) && !thread_resume(UINT64_MAX));
    a = process_create("memory-a", concurrent_memory, (void *)1); b = process_create("memory-b", concurrent_memory, (void *)2);
    KASSERT(a && b && process_wait(a, &status) && status == 0 && process_wait(b, &status) && status == 0);
    pmm_get_stats(&pa); vmm_get_stats(&va); heap_get_stats(&ha);
    KASSERT(pb.free_pages == pa.free_pages && pb.allocated_pages == pa.allocated_pages &&
        vb.mapped_pages == va.mapped_pages && vb.table_pages == va.table_pages && hb.allocations == ha.allocations &&
        hb.mapped_bytes == ha.mapped_bytes && hb.requested_bytes == ha.requested_bytes);
    log_info("test", "Preempcao: CPU sem yield, 15 GPRs, RFLAGS/DF, quantum, suspensao e regioes criticas OK.");
    log_info("test", "Escalonador: fila FIFO, concorrencia PMM/VMM/heap e ausencia de vazamentos OK.");
}
