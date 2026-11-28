#include <table.h>
#include <console.h>
#include <serial.h>
#include <io.h>
void table_print(const struct text_table *t,const char *const *cells) {
    char line[TABLE_LINE]; size_t bytes=table_format(t,cells,line,sizeof line);
    if(!bytes) return;
    uint64_t flags=irq_save(); console_write_n(line,bytes); serial_write_n(line,bytes); irq_restore(flags);
}
void table_header(const struct text_table *t) {
    const char *cells[TABLE_COLUMNS]; for(size_t i=0;i<t->count;++i) cells[i]=t->columns[i].heading;
    table_print(t,cells);
}
