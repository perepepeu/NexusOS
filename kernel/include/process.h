#ifndef NEXUS_PROCESS_H
#define NEXUS_PROCESS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <hal/time.h>

enum { PROCESS_MAX = 32, THREAD_MAX = 64, PROCESS_NAME = 24 };
enum { SCHEDULER_QUANTUM_TICKS = 5, SCHEDULER_TICK_HZ = HAL_TIME_HZ };
enum process_state { PROCESS_UNUSED, PROCESS_READY, PROCESS_RUNNING, PROCESS_BLOCKED, PROCESS_TERMINATED };
enum process_block_reason { PROCESS_NOT_BLOCKED, PROCESS_BLOCK_SLEEP, PROCESS_BLOCK_WAIT, PROCESS_BLOCK_JOIN, PROCESS_BLOCK_MIXED, PROCESS_BLOCK_INPUT, PROCESS_BLOCK_SUSPEND, PROCESS_BLOCK_EVENT };
struct scheduler_info { uint64_t switches, preemptions, deferred_ticks; unsigned int ready, quantum_ticks, slice_ticks; };
struct process_info {
    uint64_t pid, parent, cpu_ticks;
    size_t threads;
    size_t resources;
    bool user_mode;
    enum process_state state;
    enum process_block_reason blocked_on;
    int exit_status;
    char name[PROCESS_NAME];
};
struct thread_info {
    uint64_t tid, pid, cpu_ticks;
    enum process_state state;
    enum process_block_reason blocked_on;
    int exit_status;
    char name[PROCESS_NAME];
};
/* Processos de kernel preemptivos; API fora de IRQ/NMI, em uma CPU.
 * Entry/argumento devem continuar validos ate a execucao terminar. */
bool process_init(void);
uint64_t process_create(const char *name, void (*entry)(void *), void *argument);
uint64_t process_current_pid(void);
uint64_t thread_current_tid(void);
uint64_t thread_create(const char *name, void (*entry)(void *), void *argument);
bool thread_join(uint64_t tid, int *status);
__attribute__((noreturn)) void thread_exit(int status);
void process_yield(void);
void process_sleep(uint64_t ticks);
bool process_kill(uint64_t pid, int status);
bool process_wait(uint64_t child, int *status);
__attribute__((noreturn)) void process_exit(int status);
size_t process_snapshot(struct process_info *out, size_t capacity);
size_t thread_snapshot(struct thread_info *out, size_t capacity);
const char *process_state_name(enum process_state state);
void process_on_tick(uint64_t now);
void process_preempt(void); /* Somente IRQ0, apos EOI, com IRQs desabilitadas. */
void process_preempt_disable(void);
void process_preempt_enable(void);
void scheduler_snapshot(struct scheduler_info *out);
bool thread_suspend(uint64_t tid);
bool thread_resume(uint64_t tid);
void scheduler_selftest(void);
/* Integracao com teclado: chamadas com IRQs desabilitadas; wake nao troca contexto. */
bool process_keyboard_block(void);
void process_keyboard_wake(void);
/* Kernel-only event counter; zero initialize and retain while any waiter exists.
 * One CPU, task context with IRQs enabled. Sequence/check/block is atomic w.r.t.
 * notify, so a signal arriving before wait cannot be lost. No allocation/polling. */
struct process_event { uint64_t sequence; };
uint64_t process_event_sequence(struct process_event *);
bool process_event_wait(struct process_event *,uint64_t observed);
void process_event_notify(struct process_event *);
/* Timeout in ticks: zero is infinite. IRQ-safe notify never schedules. */
bool process_event_wait_timeout(struct process_event *,uint64_t observed,uint64_t ticks);
void process_event_notify_irq(struct process_event *);
void process_selftest(bool guard_fault);
#endif
