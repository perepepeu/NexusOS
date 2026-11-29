#include <hal/executable.h>
#include <hal/page.h>
#include <elf64.h>
_Static_assert(sizeof(struct elf64_header) == 64, "ELF64 header");
_Static_assert(sizeof(struct elf64_phdr) == 56, "ELF64 program header");
static uint64_t little(const unsigned char *p, unsigned int bytes) {
    uint64_t value = 0;
    for (unsigned int i = 0; i < bytes; ++i) value |= (uint64_t)p[i] << (i * 8);
    return value;
}
static void header_decode(const unsigned char *p, struct elf64_header *h) {
    *h = (struct elf64_header){0};
    for (unsigned int i = 0; i < 16; ++i) h->ident[i] = p[i];
    h->type = little(p+16,2); h->machine = little(p+18,2); h->version = little(p+20,4);
    h->entry = little(p+24,8); h->phoff = little(p+32,8); h->shoff = little(p+40,8);
    h->flags = little(p+48,4); h->ehsize = little(p+52,2); h->phentsize = little(p+54,2);
    h->phnum = little(p+56,2); h->shentsize = little(p+58,2); h->shnum = little(p+60,2); h->shstrndx = little(p+62,2);
}
static void program_decode(const unsigned char *p, struct elf64_phdr *h) {
    *h = (struct elf64_phdr){.type=little(p,4),.flags=little(p+4,4),
        .offset=little(p+8,8),.vaddr=little(p+16,8),.paddr=little(p+24,8),
        .filesz=little(p+32,8),.memsz=little(p+40,8),.align=little(p+48,8)};
}

enum elf64_result elf64_validate(const void *image, size_t bytes, struct elf64_plan *out) {
    if (!out) return ELF64_ARGUMENT;
    *out = (struct elf64_plan){0};
    if (!image) return ELF64_ARGUMENT;
    if (bytes > ELF64_MAX_FILE) return ELF64_LIMIT;
    if (bytes < sizeof(struct elf64_header)) return ELF64_TRUNCATED;
    struct elf64_header h; header_decode(image, &h);
    if (h.ident[0] != 0x7f || h.ident[1] != 'E' || h.ident[2] != 'L' || h.ident[3] != 'F') return ELF64_HEADER;
    if (h.ident[4] != 2 || h.ident[5] != 1 || h.ident[6] != 1 ||
            h.type != 2 || h.version != 1) return ELF64_UNSUPPORTED;
    struct hal_executable_format format = {h.ident[4],h.ident[5],h.ident[7],h.ident[8],h.machine,h.flags};
    if (!hal_executable_supported(&format)) return ELF64_UNSUPPORTED;
    if (h.ehsize != sizeof h || h.phentsize != sizeof(struct elf64_phdr) || !h.phnum) return ELF64_HEADER;
    if (h.phnum > ELF64_MAX_PHDR) return ELF64_LIMIT;
    if (h.phoff < sizeof h || h.phoff > bytes || h.phnum > (bytes - h.phoff) / sizeof(struct elf64_phdr)) return ELF64_TRUNCATED;
    /* Sections nao sao usadas para mapear memoria. Se presentes, validar o
     * intervalo declarado; contagens estendidas nao fazem parte deste loader. */
    if (h.shnum) {
        if (h.shentsize != 64 || h.shoff < sizeof h || h.shoff > bytes ||
            h.shnum > (bytes - h.shoff) / 64 || h.shstrndx >= h.shnum) return ELF64_HEADER;
    } else if (h.shoff || h.shstrndx || (h.shentsize && h.shentsize != 64)) return ELF64_UNSUPPORTED;
    struct elf64_plan plan = {.entry = h.entry}; bool executable_entry = false;
    for (unsigned int i = 0; i < h.phnum; ++i) {
        struct elf64_phdr p;
        program_decode((const unsigned char *)image + h.phoff + i * sizeof p, &p);
        /* PT_DYNAMIC, PT_INTERP e PT_TLS exigem runtime nao implementado. */
        if (p.type == 2 || p.type == 3 || p.type == 7) return ELF64_UNSUPPORTED;
        if (p.type == 0x6474e551 && (p.flags & 1)) return ELF64_PERMISSIONS; /* GNU_STACK executavel. */
        if (p.type != 1) {
            /* Metadados conhecidos, sem efeito de mapeamento. */
            if (p.type != 0 && p.type != 4 && p.type != 6 && p.type != 0x6474e550 && p.type != 0x6474e551 &&
                    p.type != 0x6474e552 && p.type != 0x6474e553) return ELF64_UNSUPPORTED;
            if (p.offset > bytes || p.filesz > bytes - p.offset) return ELF64_TRUNCATED;
            continue;
        }
        if (p.filesz > p.memsz) return ELF64_SEGMENT;
        if (p.offset > bytes || p.filesz > bytes - p.offset) return ELF64_TRUNCATED;
        if (!p.memsz) continue;
        if (p.vaddr < HAL_PAGE_SIZE || p.vaddr >= USER_ADDRESS_END || p.memsz > USER_ADDRESS_END - p.vaddr) return ELF64_SEGMENT;
        if ((p.flags & ~7u) || !(p.flags & 4) || ((p.flags & 3) == 3)) return ELF64_PERMISSIONS;
        if ((p.align > 1 && ((p.align & (p.align - 1)) || ((p.vaddr - p.offset) & (p.align - 1)))) ||
                ((p.vaddr ^ p.offset) & HAL_PAGE_MASK)) return ELF64_SEGMENT;
        uint64_t first = p.vaddr & ~HAL_PAGE_MASK, end = (p.vaddr + p.memsz + HAL_PAGE_MASK) & ~HAL_PAGE_MASK;
        if (first < USER_STACK_TOP + HAL_PAGE_SIZE && end > USER_STACK_BASE - HAL_PAGE_SIZE) return ELF64_OVERLAP;
        if (plan.count && first < plan.segments[plan.count - 1].end) return ELF64_OVERLAP;
        if (plan.count == ELF64_MAX_LOAD || (end - first) / HAL_PAGE_SIZE > USER_SPACE_MAX_PAGES - 4 - plan.pages) return ELF64_LIMIT;
        plan.pages += (end - first) / HAL_PAGE_SIZE;
        plan.segments[plan.count++] = (struct elf64_segment){.offset = p.offset, .vaddr = p.vaddr,
            .filesz = p.filesz, .memsz = p.memsz, .first = first, .end = end,
            .permissions = HAL_MEMORY_READ | ((p.flags & 2) ? HAL_MEMORY_WRITE : 0) | ((p.flags & 1) ? HAL_MEMORY_EXECUTE : 0)};
        if ((p.flags & 1) && h.entry >= p.vaddr && h.entry - p.vaddr < p.filesz) executable_entry = true;
    }
    if (!plan.count || !executable_entry) return ELF64_ENTRY;
    *out = plan; return ELF64_OK;
}
enum elf64_result elf64_build(struct address_space *space, const struct hal_memory_context *context, const void *image, size_t bytes, const char *name, uint64_t *entry, uint64_t *stack) {
    if (entry) *entry = 0;
    if (stack) *stack = 0;
    if (!space || hal_memory_space_ready(space) || !name || !entry || !stack) return ELF64_ARGUMENT;
    size_t length = 0;
    while (length <= ELF64_ARG0_MAX && name[length]) ++length;
    if (!length || length > ELF64_ARG0_MAX) return ELF64_ARGUMENT;
    struct elf64_plan plan; enum elf64_result result = elf64_validate(image, bytes, &plan);
    if (result != ELF64_OK) return result;
    if (!hal_memory_space_create_with(space, context)) return ELF64_MEMORY;
    for (unsigned int i = 0; i < plan.count; ++i) {
        const struct elf64_segment *s = &plan.segments[i];
        for (uint64_t va = s->first; va < s->end; va += HAL_PAGE_SIZE)
            if (!hal_memory_space_alloc(space, va, s->permissions | HAL_MEMORY_USER)) goto rollback;
        if (!hal_memory_space_copy(space, s->vaddr, (void *)((const unsigned char *)image + s->offset), s->filesz, true)) goto rollback;
    }
    for (unsigned int i = 0; i < 4; ++i)
        if (!hal_memory_space_alloc(space, USER_STACK_BASE + i * HAL_PAGE_SIZE, HAL_MEMORY_READ | HAL_MEMORY_WRITE | HAL_MEMORY_USER)) goto rollback;
    if (!hal_executable_stack_initialize(space, plan.entry, USER_STACK_BASE, USER_STACK_TOP - USER_STACK_BASE,
            name, length + 1, stack)) goto rollback;
    *entry = plan.entry; return ELF64_OK;
rollback:
    return hal_memory_space_destroy_with(space, context->kernel_space) ? ELF64_MEMORY : ELF64_STATE;
}
const char *elf64_error(enum elf64_result error) {
    static const char *const messages[] = {"OK", "argumento invalido", "cabecalho invalido", "formato/recurso nao suportado",
        "arquivo truncado", "segmento invalido", "permissoes invalidas", "paginas sobrepostas/reservadas",
        "limite excedido", "entry point invalido", "memoria insuficiente", "estado interno invalido", "erro de leitura VFS"};
    return (unsigned int)error < sizeof messages / sizeof *messages ? messages[error] : "erro desconhecido";
}
