#include <arch/interrupts.h>

void x86_fault_decode(const struct interrupt_frame *frame, uint64_t address,
        struct hal_fault_info *out) {
    static const char *const names[32] = {
        "Divide error", "Debug", "NMI", "Breakpoint", "Overflow", "Bound range",
        "Invalid opcode", "Device not available", "Double fault", "Coprocessor segment",
        "Invalid TSS", "Segment not present", "Stack fault", "General protection",
        "Page fault", "Reserved", "x87 exception", "Alignment check", "Machine check",
        "SIMD exception", "Virtualization", "Control protection", "Reserved", "Reserved",
        "Reserved", "Reserved", "Reserved", "Reserved", "Hypervisor injection",
        "VMM communication", "Security exception", "Reserved",
    };

    enum hal_fault_kind kind = HAL_FAULT_OTHER;
    switch (frame->vector) {
    case 0: kind = HAL_FAULT_DIVIDE; break;
    case 1: case 3: kind = HAL_FAULT_DEBUG; break;
    case 2: kind = HAL_FAULT_NMI; break;
    case 6: kind = HAL_FAULT_INVALID_OPCODE; break;
    case 8: kind = HAL_FAULT_DOUBLE; break;
    case 13: kind = HAL_FAULT_PROTECTION; break;
    case 14: kind = HAL_FAULT_PAGE; break;
    case 18: kind = HAL_FAULT_MACHINE_CHECK; break;
    }
    bool page = kind == HAL_FAULT_PAGE;
    *out = (struct hal_fault_info){
        .kind = kind, .name = frame->vector < 32 ? names[frame->vector] : "Interrupcao inesperada",
        .code = frame->vector, .detail = frame->error, .flags = frame->rflags,
        .instruction_pointer = frame->rip, .stack_pointer = frame->rsp,
        .address = page ? address : 0, .address_valid = page,
        .access = page && (frame->error & 16) ? HAL_FAULT_EXECUTE :
            page && (frame->error & 2) ? HAL_FAULT_WRITE : HAL_FAULT_READ,
        .from_user = (frame->cs & 3) == 3,
        .critical = kind == HAL_FAULT_NMI || kind == HAL_FAULT_DOUBLE || kind == HAL_FAULT_MACHINE_CHECK,
        .protection_violation = page && (frame->error & 1), .native_context = frame,
    };
}
