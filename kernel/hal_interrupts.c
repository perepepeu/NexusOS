#include <hal/irq_controller.h>
#include <stddef.h>

struct irq_slot { hal_irq_handler handler; void *context; };
static struct irq_slot slots[HAL_IRQ_CAPACITY];
static struct hal_irq_controller controller;
static bool installed;
static unsigned int dispatch_depth;

bool hal_irq_controller_install(const struct hal_irq_controller *selected) {
    if (hal_interrupts_enabled() || installed || !selected ||
            !selected->line_count || selected->line_count > HAL_IRQ_CAPACITY ||
            !selected->begin || !selected->end || !selected->mask) return false;
    controller = *selected; installed = true; return true;
}
unsigned int hal_irq_count(void) { return installed ? controller.line_count : 0; }
bool hal_irq_register(unsigned int line, hal_irq_handler handler, void *context) {
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = installed && line < controller.line_count && handler && !dispatch_depth;
    if (ok) {
        ok = !slots[line].handler;
        if (ok) slots[line] = (struct irq_slot){handler, context};
    }
    hal_interrupt_restore(state); return ok;
}
bool hal_irq_unregister(unsigned int line, hal_irq_handler handler, void *context) {
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = installed && line < controller.line_count && handler && !dispatch_depth;
    if (ok) {
        ok = slots[line].handler == handler && slots[line].context == context;
        if (ok) ok = controller.mask(controller.context, line, true);
        if (ok) slots[line] = (struct irq_slot){0};
    }
    hal_interrupt_restore(state); return ok;
}
bool hal_irq_mask(unsigned int line, bool masked) {
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = installed && line < controller.line_count && controller.mask(controller.context, line, masked);
    hal_interrupt_restore(state); return ok;
}
bool hal_irq_dispatch(unsigned int line) {
    if (hal_interrupts_enabled() || !installed || line >= controller.line_count) return false;
    if (!controller.begin(controller.context, line)) return false;
    ++dispatch_depth;
    if (slots[line].handler) slots[line].handler(line, slots[line].context);
    hal_interrupt_disable();
    --dispatch_depth;
    controller.end(controller.context, line);
    return true;
}
