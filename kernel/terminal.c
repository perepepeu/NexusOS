#include <hal/time.h>
#include <hal/timer.h>
#include <i18n.h>
#include <stdbool.h>
#include <stdint.h>
#include <console.h>
#include <interrupts.h>
#include <keyboard.h>
#include <log.h>
#include <serial.h>
#include <terminal.h>
#include <version.h>
#include <power.h>
#include <memory.h>
#include <pmm.h>
#include <vmm.h>
#include <heap.h>
#include <process.h>
#include <io.h>
#include <user_mode.h>
#include <programs.h>
#include <monitor.h>
#include <ata.h>
#include <devices.h>
#include <vfs.h>
#include <fat32.h>
#include <utf8.h>
#include <table.h>
#include <terminal_view.h>
#include <grapheme.h>
#include <ui.h>
#include <settings.h>
#include <completion.h>
#include <runtime.h>

enum { LINE_SIZE = 128, HISTORY_SIZE = 8 };
static char prompt[VFS_PATH_MAX + 9];
static char history[HISTORY_SIZE][LINE_SIZE];
static unsigned int history_head, history_count;
static void poll_keyboard(void) { if(inb(0x64)&1)keyboard_poll(); }

static void put(const char *text) { uint64_t flags = irq_save(); console_write(text); serial_write(text); irq_restore(flags); }

static void number(uint64_t value, bool both) {
    char digits[21], text[2] = {0, 0};
    unsigned int count = 0;
    do { digits[count++] = '0' + value % 10; value /= 10; } while (value);
    while (count) { text[0] = digits[--count]; if (both) put(text); else serial_write(text); }
}

static void hex(uint64_t value) {
    const char digits[] = "0123456789abcdef";
    char buffer[16], text[2] = {0, 0};
    unsigned int used = 0;
    do { buffer[used++] = digits[value & 15]; value >>= 4; } while (value);
    put("0x");
    while (used) { text[0] = buffer[--used]; put(text); }
}

static void memory_bytes(const char *label, uint64_t bytes) {
    put(label); number(bytes, true); put(" bytes ("); number(bytes / (1024 * 1024), true); put(" MiB)\n");
}

static void memory_summary(void) {
    const struct memory_stats *stats = memory_get_stats();
    if (!stats->valid) { put(msg(M_TEXT_MEMORY_MAP_UNAVAILABLE_729EAF)); return; }
    put(msg(M_TEXT_PHYSICAL_MEMORY_LIMINE_MAP_REGIONS_F5E1A8)); number(stats->region_count, true); put("\n");
    memory_bytes(msg(M_TEXT_TOTAL_IDENTIFIED_RAM_62CF13), stats->ram_bytes);
    memory_bytes(msg(M_TEXT_USABLE_AT_BOOT_0E259B), stats->bytes[MEMORY_USABLE]);
    put(msg(M_TEXT_USABLE_4_KIB_PAGES_F1BB5E)); number(stats->usable_pages, true); put("\n");
    memory_bytes(msg(M_TEXT_BOOTLOADER_RECLAIMABLE_LATER_2F3822), stats->bytes[MEMORY_BOOTLOADER]);
    memory_bytes(msg(M_TEXT_ACPI_RECLAIMABLE_LATER_6EF3BE), stats->bytes[MEMORY_ACPI]);
    memory_bytes(msg(M_TEXT_KERNEL_AND_MODULES_DF89C0), stats->bytes[MEMORY_KERNEL]);
    memory_bytes(msg(M_TEXT_ACPI_NVS_DDC6AB), stats->bytes[MEMORY_NVS]);
    memory_bytes(msg(M_TEXT_RESERVED_MMIO_387CDC), stats->bytes[MEMORY_RESERVED]);
    memory_bytes(msg(M_TEXT_FRAMEBUFFER_91A1B7), stats->bytes[MEMORY_FRAMEBUFFER]);
    memory_bytes(msg(M_TEXT_BAD_MEMORY_DE52CC), stats->bytes[MEMORY_BAD]);
    memory_bytes(msg(M_TEXT_UNKNOWN_TYPE_RESERVED_7B1824), stats->bytes[MEMORY_UNKNOWN]);
    put(msg(M_TEXT_LARGEST_PAGED_BLOCK_1EDB0D)); hex(stats->largest_base); put(msg(M_TEXT_SIZE_91D859));
    number(stats->largest_bytes, true); put(" bytes\n");
    struct pmm_stats allocator;
    pmm_get_stats(&allocator);
    memory_bytes(msg(M_TEXT_FREE_IN_ALLOCATOR_A6D9BE), allocator.free_pages * MEMORY_PAGE_SIZE);
    put(msg(M_TEXT_BOOTLOADER_AND_ACPI_MEMORY_HAVE_NOT_BEEN_82E30B));
}

static void page_summary(void) {
    struct pmm_stats s;
    pmm_get_stats(&s);
    if (!s.ready) { put(msg(M_TEXT_PAGE_ALLOCATOR_UNAVAILABLE_A838FC)); return; }
    put(msg(M_TEXT_PHYSICAL_ALLOCATOR_FOR_4_KIB_PAGES_TOTAL_5A4A24)); number(s.total_pages, true);
    put(msg(M_TEXT_FREE_PAGES_ED67F3)); number(s.free_pages, true);
    put(msg(M_TEXT_ALLOCATED_PAGES_C7F704)); number(s.allocated_pages, true);
    put(msg(M_TEXT_METADATA_PAGES_7956B2)); number(s.metadata_pages, true);
    put(msg(M_TEXT_PHYSICAL_BITMAP_12557F)); hex(s.metadata_address);
    put(msg(M_TEXT_BITMAP_BYTES_AF57A7)); number(s.bitmap_bytes, true);
    put(msg(M_TEXT_USABLE_RANGES_C3AFEA)); number(s.range_count, true); put("\n");
}

static void virtual_summary(void) {
    struct vmm_stats s;
    vmm_get_stats(&s);
    if (!s.ready) { put(msg(M_TEXT_VIRTUAL_MEMORY_UNAVAILABLE_CC6511)); return; }
    put(msg(M_TEXT_KERNEL_VIRTUAL_MEMORY_4_LEVELS_PHYSICAL__3738B4)); hex(s.root_address);
    put(msg(M_TEXT_PRIVATE_WINDOW_86804C)); hex(s.window_base);
    put(msg(M_TEXT_WINDOW_SIZE_B68976)); number(s.window_size, true); put(msg(M_TEXT_BYTES_MAPPED_PAGES_8019A4));
    number(s.mapped_pages, true); put(msg(M_TEXT_PRIVATE_TABLES_6A2F52)); number(s.table_pages, true);
    put(msg(M_TEXT_PAGES_PAGES_4_KIB_SUPERVISOR_NX_AND_WP_E_E5AADD));
}

static void heap_summary(void) {
    heap_check();
    struct heap_stats s; heap_get_stats(&s);
    put(msg(M_TEXT_HEAP_INTEGRITY_OK_614F11));
    put(msg(M_TEXT_KERNEL_HEAP_16_BYTE_ALIGNMENT_ACTIVE_ALL_B62C76)); number(s.allocations, true);
    put(msg(M_TEXT_ACTIVE_ARENAS_1AD85F)); number(s.arenas, true);
    memory_bytes(msg(M_TEXT_REQUESTED_BYTES_016F44), s.requested_bytes);
    memory_bytes(msg(M_TEXT_MAPPED_BYTES_8E9EEF), s.mapped_bytes);
    put(msg(M_TEXT_VIRTUAL_LIMIT_64_MIB_RW_NX_PAGES_ALLOCAT_2E99E8));
}

static void memory_map(void) {
    const struct memory_stats *stats = memory_get_stats();
    if (!stats->valid) { put(msg(M_TEXT_MEMORY_MAP_UNAVAILABLE_729EAF)); return; }
    const struct table_column columns[]={{msg(M_TEXT_REG_F01F06),3,true},{"BASE",18,true},{msg(M_TEXT_SIZE_962906),20,true},{msg(M_TEXT_CODE_CA8C63),4,true},{msg(M_TEXT_TYPE_CD4C8E),22,false}};
    struct text_table table; table_init(&table,columns,5);
    for(unsigned int i=0;i<stats->region_count;++i) { char type[21]; text_u64(type,memory_get_region(i)->source_type); table_measure(&table,3,type); }
    table_header(&table);
    for (unsigned int i = 0; i < stats->region_count; ++i) {
        const struct memory_region *entry = memory_get_region(i);
        char index[21],base[19],size[21],type[21]; text_u64(index,i); text_hex(base,entry->base); text_u64(size,entry->length); text_u64(type,entry->source_type);
        const char *cells[]={index,base,size,type,memory_type_name(entry)}; table_print(&table,cells);
    }
}

static void copy(char *destination, const char *source) {
    unsigned int i = 0;
    while (i + 1 < LINE_SIZE && source[i]) { destination[i] = source[i]; ++i; }
    destination[i] = 0;
}

static unsigned int length(const char *text) {
    unsigned int count = 0;
    while (text[count]) ++count;
    return count;
}

static bool equal(const char *left, const char *right) {
    while (*left && *right) {
        char c = *left++;
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c != *right++) return false;
    }
    return !*left && !*right;
}

static void redraw(const char *line, unsigned int cursor) {
    size_t columns=console_columns(); if(columns>80) columns=80;
    struct terminal_window window=terminal_line_window(line,cursor,columns,grapheme_columns(prompt,length(prompt)));
    uint64_t flags = irq_save();
    console_input(prompt, line, cursor);
    serial_write("\r\x1b[2K"); serial_write(prompt); serial_write_n(line+window.start,window.end-window.start);
    serial_write("\r");
    if(window.caret_column) { serial_write("\x1b["); number(window.caret_column, false); serial_write("C"); }
    irq_restore(flags);
}

static void refresh_prompt(void) {
    char path[VFS_PATH_MAX];
    if(vfs_getcwd(path,sizeof path)!=VFS_OK) { path[0]='?'; path[1]=0; }
    size_t columns=console_columns(); if(columns>80) columns=80;
    (void)terminal_prompt_format(path,columns,prompt,sizeof prompt);
}

static void autocomplete(char *line,unsigned int *used,unsigned int *cursor) {
    static struct completion c;
    if(!completion_begin(&c,line,*cursor))return;
    if(!c.argument){for(size_t i=0;i<shell_count();++i)completion_add(&c,shell_get(i)->name);}
    else {
        char previous[LINE_SIZE];memcpy(previous,line,c.start);previous[c.start]=0;
        struct shell_words words;
        if(shell_parse(previous,&words)!=SHELL_PARSE_OK || !words.argc)return;
        const struct shell_command *command=shell_find(words.argv[0]);
        if(!command || (!command->paths && !shell_equal(command->name,"run")))return;
        if(shell_equal(command->name,"run") && c.argument==1)
            for(size_t i=0;i<programs_count();++i)completion_add(&c,programs_get(i)->name);
        char directory[LINE_SIZE],candidate[LINE_SIZE];size_t slash=0;
        for(size_t i=0;c.prefix[i];++i)if(c.prefix[i]=='/')slash=i+1;
        if(slash){memcpy(directory,c.prefix,slash);directory[slash]=0;}else strcpy(directory,".");
        int fd;
        if(vfs_open(directory,VFS_READ|VFS_OPEN_DIR,&fd)==VFS_OK){
            struct vfs_dirent entry;bool end=false;
            while(vfs_readdir(fd,&entry,&end)==VFS_OK && !end){
                size_t n=strlen(entry.name);bool dir=entry.type==VFS_DIRECTORY;
                if(slash+n+dir>=sizeof candidate)continue;
                memcpy(candidate,c.prefix,slash);memcpy(candidate+slash,entry.name,n);n+=slash;
                if(dir)candidate[n++]='/';
                candidate[n]=0;completion_add(&c,candidate);
            }
            vfs_close(fd);
        }
    }
    size_t position=*cursor;
    if(completion_apply(&c,line,LINE_SIZE,&position)){*cursor=(unsigned int)position;*used=(unsigned int)strlen(line);}
    if(c.matches>1){console_commit_input(prompt,line);put("\n");
        for(size_t i=0;i<c.listed;++i){put(c.names[i]);put("\n");}
        if(c.matches>c.listed)put("...\n");
    }
}

static void clear_screen(void) {
    uint64_t flags = irq_save();
    console_clear();
    serial_write("\x1b[2J\x1b[H");
    irq_restore(flags);
}

static unsigned int history_slot(unsigned int position) {
    return (history_head + HISTORY_SIZE - history_count + position) % HISTORY_SIZE;
}

static void signed_number(int value) {
    if (value < 0) { put("-"); number((uint64_t)(-(int64_t)value), true); }
    else number((uint64_t)value, true);
}
static bool pid_argument(const char *text, uint64_t *pid) {
    uint64_t value = 0;
    if (!*text) return false;
    while (*text) {
        if (*text < '0' || *text > '9' || value > (UINT64_MAX - (unsigned int)(*text - '0')) / 10) return false;
        value = value * 10 + (unsigned int)(*text++ - '0');
    }
    *pid = value; return value != 0;
}
static void process_summary(void) {
    struct process_info list[PROCESS_MAX];
    size_t count = process_snapshot(list, PROCESS_MAX);
    const struct table_column columns[]={{"PID",3,true},{"PPID",4,true},{msg(M_TEXT_STATE_F16FE7),10,false},{"THREADS",7,true},
        {"TICKS",5,true},{msg(M_TEXT_EXIT_6061CF),5,true},{msg(M_TEXT_MODE_AB06B3),4,false},{msg(M_TEXT_NAME_A7FF72),24,false}};
    struct text_table table; table_init(&table,columns,8);
    for(size_t i=0;i<count;++i) {
        char n[21]; text_u64(n,list[i].pid); table_measure(&table,0,n); text_u64(n,list[i].parent); table_measure(&table,1,n);
        text_u64(n,list[i].threads); table_measure(&table,3,n); text_u64(n,list[i].cpu_ticks); table_measure(&table,4,n);
        text_i64(n,list[i].exit_status); table_measure(&table,5,n);
    }
    table_fit(&table,console_columns(),7); put(msg(M_TEXT_PREEMPTIVE_PROCESSES_EE556C)); table_header(&table);
    for (size_t i = 0; i < count; ++i) {
        char pid[21],parent[21],threads[21],ticks[21],status[21];
        text_u64(pid,list[i].pid); text_u64(parent,list[i].parent); text_u64(threads,list[i].threads);
        text_u64(ticks,list[i].cpu_ticks); text_i64(status,list[i].exit_status);
        const char *cells[]={pid,parent,process_state_name(list[i].state),threads,ticks,status,list[i].user_mode ? "R3":"R0",list[i].name};
        table_print(&table,cells);
    }
}
static void top_summary(void) {
    struct process_info before[PROCESS_MAX], after[PROCESS_MAX];
    struct monitor_row rows[PROCESS_MAX];
    uint64_t flags = irq_save(), start = hal_time_ticks();
    size_t n_before = process_snapshot(before, PROCESS_MAX); irq_restore(flags);
    process_sleep(SCHEDULER_TICK_HZ);
    flags = irq_save(); uint64_t elapsed = hal_time_ticks() - start;
    size_t n_after = process_snapshot(after, PROCESS_MAX); irq_restore(flags);
    size_t count = monitor_build(before, n_before, after, n_after, elapsed, rows, PROCESS_MAX);
    put(msg(M_TEXT_TOP_WINDOW_522617)); number(elapsed, true); put(msg(M_TEXT_TICKS_CPU_PER_PID_INCLUDES_KERNEL_AND_ID_037FE3));
    const struct table_column columns[]={{"PID",3,true},{msg(M_TEXT_STATE_F16FE7),10,false},{"CPU%",6,true},{"TICKS",5,true},{msg(M_TEXT_MODE_AB06B3),4,false},{msg(M_TEXT_NAME_A7FF72),24,false}};
    struct text_table table; table_init(&table,columns,6);
    for(size_t i=0;i<count;++i) { char n[21]; text_u64(n,rows[i].process.pid); table_measure(&table,0,n); text_u64(n,rows[i].ticks); table_measure(&table,3,n); }
    table_fit(&table,console_columns(),5); table_header(&table);
    for (size_t i = 0; i < count; ++i) {
        char pid[21],ticks[21],cpu[24]; text_u64(pid,rows[i].process.pid); text_u64(ticks,rows[i].ticks);
        text_u64(cpu,rows[i].permille/10); size_t n=length(cpu); cpu[n++]='.'; cpu[n++]=(char)('0'+rows[i].permille%10); cpu[n++]='%'; cpu[n]=0;
        const char *cells[]={pid,process_state_name(rows[i].process.state),cpu,ticks,rows[i].process.user_mode ? "R3":"R0",rows[i].process.name}; table_print(&table,cells);
    }
    put(msg(M_TEXT_TOP_SAMPLE_COMPLETE_272C70));
}
static void thread_summary(void) {
    struct thread_info list[THREAD_MAX];
    size_t count = thread_snapshot(list, THREAD_MAX);
    const struct table_column columns[]={{"TID",3,true},{"PID",3,true},{msg(M_TEXT_STATE_F16FE7),10,false},{"TICKS",5,true},{msg(M_TEXT_EXIT_6061CF),5,true},{msg(M_TEXT_NAME_A7FF72),24,false}};
    struct text_table table; table_init(&table,columns,6);
    for(size_t i=0;i<count;++i) {
        char n[21]; text_u64(n,list[i].tid); table_measure(&table,0,n); text_u64(n,list[i].pid); table_measure(&table,1,n);
        text_u64(n,list[i].cpu_ticks); table_measure(&table,3,n); text_i64(n,list[i].exit_status); table_measure(&table,4,n);
    }
    table_fit(&table,console_columns(),5); put(msg(M_TEXT_KERNEL_THREADS_189AC7)); table_header(&table);
    for (size_t i = 0; i < count; ++i) {
        char tid[21],pid[21],ticks[21],status[21]; text_u64(tid,list[i].tid); text_u64(pid,list[i].pid);
        text_u64(ticks,list[i].cpu_ticks); text_i64(status,list[i].exit_status);
        const char *cells[]={tid,pid,process_state_name(list[i].state),ticks,status,list[i].name}; table_print(&table,cells);
    }
}
static void demo_process(void *argument) {
    (void)argument;
    for (unsigned int i = 0; i < 5; ++i) process_sleep(SCHEDULER_TICK_HZ);
}
static void timer_description(bool colon) {
    struct hal_timer_info timer;
    if (!hal_timer_info(&timer)) { put(msg(M_TIMER_UNAVAILABLE)); return; }
    put(timer.source); put(colon ? ": " : " "); number(timer.physical_hz, true); put(" Hz");
}
static void scheduler_summary(void) {
    struct scheduler_info s; scheduler_snapshot(&s);
    put(msg(M_TEXT_SCHEDULER_PREEMPTIVE_ROUND_ROBIN_PIT_100_AAD48D)); timer_description(true); put("\nQuantum: "); number(s.quantum_ticks, true);
    put(" ticks ("); number(hal_time_ticks_to_ms(s.quantum_ticks), true);
    put(msg(M_TEXT_MS_FIFO_READY_QUEUE_B42867)); number(s.ready, true);
    put(msg(M_TEXT_CONTEXT_SWITCHES_38E02A)); number(s.switches, true);
    put(msg(M_TEXT_PREEMPTIONS_618C4C)); number(s.preemptions, true);
    put(msg(M_TEXT_DEFERRED_TICKS_IN_CRITICAL_SECTIONS_EF922D)); number(s.deferred_ticks, true); put("\n");
}

static void save_history(const char *line) {
    copy(history[history_head], line);
    history_head = (history_head + 1) % HISTORY_SIZE;
    if (history_count < HISTORY_SIZE) ++history_count;
}
static void program_summary(void) {
    put(msg(M_TEXT_ELF64_PROGRAMS_LIMINE_MODULES_17FC57));
    const struct table_column columns[]={{msg(M_TEXT_NAME_A7FF72),12,false},{"BYTES",8,true},{"ENTRY",18,true},{"SEG",3,true},{msg(M_TEXT_STATE_F16FE7),24,false}};
    struct text_table table; table_init(&table,columns,5);
    for(size_t i=0;i<programs_count();++i) table_measure(&table,0,programs_get(i)->name);
    table_fit(&table,console_columns(),4); table_header(&table);
    for (size_t i = 0; i < programs_count(); ++i) {
        const struct boot_program *p = programs_get(i);
        char bytes[21],entry[19],segments[21]; text_u64(bytes,p->bytes); text_hex(entry,p->entry); text_u64(segments,p->segments);
        const char *cells[]={p->name,bytes,entry,segments,ui_elf_error(p->validation)}; table_print(&table,cells);
    }
}

static void command(char *line, const char *bootloader, const char *boot_version) {
    char *first=line;while(*first==' ' || *first=='\t')++first;if(!*first)return;
    save_history(line);
    struct shell_words words;
    if(shell_parse(line,&words)!=SHELL_PARSE_OK){ui_error(msg(M_PARSE_ERROR));return;}
    if(!words.argc)return;
    const struct shell_command *entry=shell_find(words.argv[0]);
    if(!entry){put(msg(M_STATUS_ERROR));put(msg(M_UNKNOWN_COMMAND));put(words.argv[0]);put(msg(M_TEXT_TYPE_HELP_7ACB94));return;}
    words.argv[0]=(char *)entry->name;const char *name=entry->name;
    bool help=shell_help_requested(&words);
    if(help || equal(name,"help")) {
        if(!help && words.argc>2){ui_usage(entry);return;}
        const struct shell_command *selected=help ? entry:words.argc>1 ? shell_find(words.argv[1]):0;
        if(!help && words.argc>1 && !selected){put(msg(M_UNKNOWN_COMMAND));put(words.argv[1]);put("\n");return;}
        ui_help(selected);return;
    }
    if(words.argc-1<entry->min || words.argc-1>entry->max) {
        put(msg(M_STATUS_ERROR));
        if(entry->max==0){put(msg(M_USAGE));put(name);put(msg(M_TEXT_NO_ARGUMENTS_DC67DE));}
        else if(equal(name,"run"))put(msg(M_TEXT_USAGE_RUN_NAME_ONE_PROGRAM_2DB81E));
        else ui_usage(entry);
        return;
    }
    if(entry->group==SHELL_UI){ui_command(&words);return;}
    if(entry->group==SHELL_VFS){(void)vfs_terminal_command(words.argc,words.argv);return;}
    if(entry->group==SHELL_FAT){(void)fat32_terminal_command(words.argc,words.argv);return;}
    const char *args=words.argc>1 ? words.argv[1]:"";
    if(equal(name,"echo")){char text[SHELL_LINE];if(shell_join(&words,1,text,sizeof text)){put(text);put("\n");}return;}
    if (equal(name, "run")) {
        const struct boot_program *program = programs_find(args);
        enum elf64_result error; enum vfs_error io=VFS_OK;
        uint64_t pid = program ? process_create_elf(program->name, program->image, program->bytes, &error):process_create_elf_file(args,&error,&io);
        if(!program && io==VFS_NOT_FOUND) { put(msg(M_TEXT_PROGRAM_NOT_FOUND_TYPE_PROGRAMS_6A6058)); return; }
        if (pid) {
            uint64_t flags = irq_save();
            put(msg(M_TEXT_ELF_PROCESS_CREATED_FAA74E)); number(pid, true); put(" ("); put(program ? program->name:args); put(")\n");
            irq_restore(flags);
        }
        else { put(msg(M_TEXT_FAILED_TO_LOAD_ELF_45AAFB)); put(io ? ui_vfs_error(io):ui_elf_error(error)); put("\n"); }
        return;
    }
    if (equal(name, "kill") || equal(name, "wait")) {
        uint64_t pid;
        if (!pid_argument(args, &pid)) { put(msg(M_USAGE)); put(name); put(msg(M_TEXT_PID_POSITIVE_INTEGER_819EA8)); return; }
        if (equal(name, "kill")) {
            if (process_kill(pid, -9)) { put(msg(M_TEXT_PROCESS_TERMINATED_2485AF)); number(pid, true); put("\n"); }
            else put(msg(M_TEXT_PROCESS_MISSING_TERMINATED_OR_PROTECTED_4347A3));
        } else {
            int status;
            if (process_wait(pid, &status)) {
                put(msg(M_TEXT_PROCESS_COLLECTED_C9BAB7)); number(pid, true); put(" status="); signed_number(status); put("\n");
            } else put(msg(M_TEXT_CHILD_MISSING_OR_ALREADY_COLLECTED_12F9D9));
        }
        return;
    }
    if (equal(name, "ps")) process_summary();
    else if (equal(name, "top")) top_summary();
    else if (equal(name, "programs")) program_summary();
    else if (equal(name, "elfdemo")) {
        int a, b;
        if (programs_demo(&a, &b)) { put(msg(M_TEXT_ELF_DEMO_ALPHA_AD0837)); signed_number(a); put(" beta="); signed_number(b); put("\n"); }
        else put(msg(M_TEXT_FAILED_TO_START_WAIT_FOR_ELF_PROGRAMS_27DF7C));
    }
    else if (equal(name, "sched")) scheduler_summary();
    else if (equal(name, "threads")) thread_summary();
    else if (equal(name, "spawnuser")) {
        uint64_t pid = process_user_demo();
        if (pid) { put(msg(M_TEXT_RING3_PROCESS_CREATED_FE68B7)); number(pid, true); put(msg(M_TEXT_EXPECTED_EXIT_42_FA69BC)); }
        else put(msg(M_TEXT_FAILED_TO_CREATE_USER_PROCESS_EBEBB4));
    }
    else if (equal(name, "sysdemo")) {
        uint64_t pid = process_user_io_demo();
        if (!pid) { put(msg(M_TEXT_FAILED_TO_CREATE_SYSCALL_PROGRAM_B1BDBB)); return; }
        int status;
        if (process_wait(pid, &status)) { put(msg(M_TEXT_SYSDEMO_COMPLETED_STATUS_B8ECA4)); signed_number(status); put("\n"); }
        else put(msg(M_TEXT_FAILED_TO_WAIT_FOR_SYSCALL_PROGRAM_CADDEA));
    }
    else if (equal(name, "spawn")) {
        uint64_t pid = process_create("demo", demo_process, 0);
        if (pid) { put(msg(M_TEXT_PROCESS_CREATED_013956)); number(pid, true); put(msg(M_TEXT_DEMO_DURATION_5S_5EA1D5)); }
        else put(msg(M_TEXT_FAILED_TO_CREATE_PROCESS_INSUFFICIENT_ME_52F721));
    }
    else if (equal(name, "disks")) storage_list();
    else if (equal(name, "devices")) devices_command(words.argc,words.argv);
    else if (equal(name, "memory") || equal(name, "meminfo")) memory_summary();
    else if (equal(name, "memtest")) {
        put(msg(M_TEXT_MEMTEST_LIMITED_TO_64_OWNED_PAGES_AND_TE_B53E84));
        if (memory_test_run()) put(msg(M_TEXT_MEMTEST_PMM_VMM_AND_HEAP_OK_NO_LEAKS_7140A3));
        else put(msg(M_TEXT_MEMTEST_FAILED_INSUFFICIENT_MEMORY_INVAL_472492));
    }
    else if (equal(name, "memmap")) memory_map();
    else if (equal(name, "pmm")) page_summary();
    else if (equal(name, "vmm")) virtual_summary();
    else if (equal(name, "heap")) heap_summary();
    else if (equal(name, "reboot")) {
        if (!power_reboot()) put(msg(M_TEXT_COULD_NOT_REBOOT_TERMINAL_REMAINS_ACTIVE_E481E5));
    } else if (equal(name, "shutdown")) {
        if (!power_shutdown()) put(msg(M_TEXT_COULD_NOT_SHUT_DOWN_TERMINAL_REMAINS_ACT_8BF679));
    } else if (equal(name, "clear")) clear_screen();
    else if (equal(name, "version")) put("NexusOS " NEXUS_VERSION " (x86_64)\n");
    else if (equal(name, "uptime")) {
        uint64_t centiseconds = hal_time_monotonic_ns() / 10000000;
        put("Uptime: "); number(centiseconds / 100, true); put(".");
        if (centiseconds % 100 < 10) put("0");
        number(centiseconds % 100, true); put("s\n");
    } else if (equal(name, "sysinfo")) {
        put(msg(M_SYSTEM_LABEL));put("NexusOS " NEXUS_VERSION);put(msg(M_ARCH_BOOT));
        put(bootloader); put(" "); put(boot_version);
        put(msg(M_TEXT_TIMER_PIT_100_HZ_KEYBOARD_PS_2_CDF170)); timer_description(false); put(msg(M_KEYBOARD_PS2_LABEL)); put(keyboard_layout_name(keyboard_get_layout())); put(msg(M_TEXT_IRQ1_DROPPED_KEYBOARD_EVENTS_78C4BE));
        number(keyboard_dropped(), true); put("\n");
        put(msg(M_TEXT_USABLE_MEMORY_91E6FA)); number(memory_get_stats()->bytes[MEMORY_USABLE] / (1024 * 1024), true);
        put(" MiB\n");
        struct pmm_stats pages;
        pmm_get_stats(&pages);
        put(msg(M_TEXT_FREE_PHYSICAL_PAGES_B4B82C)); number(pages.free_pages, true); put("\n");
        put(msg(M_LOCALE_CURRENT));put(i18n_name());put("\n");
        struct console_info video;if(console_info(&video)){put(msg(M_VIDEO_LABEL));number(video.width,true);put("x");number(video.height,true);put(" pitch=");number(video.pitch,true);put(" bpp=");number(video.bpp,true);put("\n");}
    } else if (equal(name, "history")) {
        for (unsigned int i = 0; i < history_count; ++i) {
            number(i + 1, true); put(" "); put(history[history_slot(i)]); put("\n");
        }
    }
}

__attribute__((noreturn)) void terminal_run(const char *bootloader, const char *boot_version) {
    char line[LINE_SIZE] = {0}, draft[LINE_SIZE] = {0};
    unsigned int used = 0, cursor = 0, navigation = 0, dropped = keyboard_dropped();
    bool limit_warned = false;
    if(keyboard_ready())console_set_input_poll(poll_keyboard);
    settings_boot();
    ui_apply_serial_colors();
    log_info("terminal", msg(M_TEXT_TERMINAL_READY_TYPE_HELP_D083C1));
    keyboard_cancel_composition();
    refresh_prompt();
    redraw(line, cursor);
    for (;;) {
        struct key_event event;
        keyboard_wait(&event);
        if (keyboard_dropped() != dropped) {
            dropped = keyboard_dropped();
            put(msg(M_TEXT_WARNING_DROPPED_KEYBOARD_EVENTS_7BEC85)); number(dropped, true); put("\n");
            redraw(line, cursor);
        }
        if (!event.pressed || (event.modifiers & KEY_ALT)) continue;
        /* Modifier presses update the driver state but do not edit the line or
         * leave scrollback. In particular, repeated Shift+PageUp must accumulate. */
        if(event.keycode==0x2a || event.keycode==0x36 || event.keycode==0x1d || event.keycode==0x11d ||
           event.keycode==0x38 || event.keycode==0x138 || event.keycode==0x3a || event.keycode==0x45 || event.keycode==0x46)continue;
        event.keycode=event.action;
        if((event.modifiers&KEY_SHIFT) && (event.keycode==0x149 || event.keycode==0x151)){ui_scroll(event.keycode==0x149 ? 12:-12);continue;}
        console_scrollback_end();
        if (event.modifiers & KEY_CTRL) {
            if (event.keycode == 0x2e) {
                keyboard_cancel_composition();
                console_commit_input(prompt,line);
                put("^C\n"); used = cursor = 0; line[0] = 0; navigation = history_count;
            } else if (event.keycode == 0x16) {
                keyboard_cancel_composition();
                used = cursor = 0; line[0] = 0; navigation = history_count;
            }
            else if (event.keycode == 0x26) clear_screen();
            else if (event.keycode == 0x1e) cursor = 0;
            else if (event.keycode == 0x12) cursor = used;
            redraw(line, cursor); limit_warned = false;
            continue;
        }
        if (event.keycode == 0x148 || event.keycode == 0x150) {
            if (event.keycode == 0x148 && navigation > 0) {
                if (navigation == history_count) copy(draft, line);
                copy(line, history[history_slot(--navigation)]);
            } else if (event.keycode == 0x150 && navigation < history_count) {
                ++navigation;
                copy(line, navigation == history_count ? draft : history[history_slot(navigation)]);
            }
            used = cursor = length(line); limit_warned = false;
        } else if (event.keycode == 0x14b) { cursor=(unsigned int)grapheme_prev(line,cursor); }
        else if (event.keycode == 0x14d) { cursor=(unsigned int)grapheme_next(line,used,cursor); }
        else if (event.keycode == 0x147) cursor = 0;
        else if (event.keycode == 0x14f) cursor = used;
        else if (event.character == '\n') {
            console_commit_input(prompt,line);
            put("\n"); command(line, bootloader, boot_version);
            refresh_prompt();
            used = cursor = 0; line[0] = 0; navigation = history_count; limit_warned = false;
        } else if (event.character == '\b' || event.keycode == 0x153) {
            if (event.character == '\b' && cursor) {
                unsigned int previous=(unsigned int)grapheme_prev(line,cursor),bytes=cursor-previous;
                for(unsigned int i=previous;i+bytes<=used;++i) line[i]=line[i+bytes];
                cursor=previous; used-=bytes;
            } else if (event.keycode == 0x153 && cursor < used) {
                unsigned int bytes=(unsigned int)grapheme_next(line,used,cursor)-cursor;
                for(unsigned int i=cursor;i+bytes<=used;++i) line[i]=line[i+bytes];
                used-=bytes;
            }
            navigation = history_count; limit_warned = false;
        } else if(event.character=='\t') {
            autocomplete(line,&used,&cursor);navigation=history_count;limit_warned=false;
        } else if (event.character >= 32 && event.character != 127) {
            char text[8]; unsigned int bytes=0;
            bytes=(unsigned int)utf8_encode(event.character,text);
            if(event.extra) bytes+=(unsigned int)utf8_encode(event.extra,text+bytes);
            if(used+bytes>=LINE_SIZE) {
                    if (!limit_warned) { put(msg(M_TEXT_LIMIT_127_BYTES_PER_LINE_UTF_8_E8B20A)); limit_warned = true; }
            } else {
                for(unsigned int i=used+1;i>cursor;--i) line[i+bytes-1]=line[i-1];
                for(unsigned int i=0;i<bytes;++i) line[cursor+i]=text[i];
                cursor+=bytes; used+=bytes;
            }
            navigation = history_count;
        }
        redraw(line, cursor);
    }
}
