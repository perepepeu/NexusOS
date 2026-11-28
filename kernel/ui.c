#include <ui.h>
#include <console.h>
#include <serial.h>
#include <io.h>
#include <runtime.h>
#include <table.h>
#include <settings.h>
#include <font_file.h>
void ui_write(const char *text) { uint64_t flags=irq_save();console_write(text);serial_write(text);irq_restore(flags); }
void ui_number(uint64_t value) { char n[21];text_u64(n,value);ui_write(n); }
static void status(enum message_id id,const char *text) { ui_write(msg(id));ui_write(text);size_t n=strlen(text);if(!n || text[n-1]!='\n')ui_write("\n"); }
void ui_error(const char *text) { status(M_STATUS_ERROR,text); }
void ui_success(const char *text) { status(M_STATUS_OK,text); }
const char *ui_vfs_error(enum vfs_error e) {
    static const enum message_id ids[]={M_STATUS_OK,M_ERR_INVALID,M_ERR_NOT_FOUND,M_ERR_EXISTS,M_ERR_NOT_DIR,M_ERR_IS_DIR,
        M_ERR_NAME_LONG,M_ERR_NO_SPACE,M_ERR_BAD_FD,M_ERR_ACCESS,M_ERR_BUSY,M_ERR_READ_ONLY,M_ERR_UNSUPPORTED,M_ERR_IO,M_ERR_CONTEXT,M_ERR_NOT_EMPTY,M_ERR_CROSS_DEVICE};
    return msg((unsigned int)e<sizeof ids/sizeof *ids ? ids[e]:M_ERR_IO);
}
void ui_usage(const struct shell_command *command) { ui_write(msg(M_HELP_SYNTAX));ui_write(msg(command->syntax));ui_write("\n"); }
void ui_help(const struct shell_command *command) {
    if(command) {
        ui_write(command->name);ui_write(" - ");ui_write(msg(command->description));ui_write("\n");ui_usage(command);
        ui_write(msg(M_HELP_OPTIONS));ui_write(msg(command->options));ui_write(msg(M_HELP_EXAMPLE));ui_write(msg(command->example));ui_write("\n");
        return;
    }
    ui_write(msg(M_HELP_TITLE));
    const struct table_column columns[]={{msg(M_COMMAND_HEADER),10,false},{msg(M_DESCRIPTION_HEADER),64,false}};
    struct text_table table;table_init(&table,columns,2);table_fit(&table,console_columns(),1);table_header(&table);
    for(size_t i=0;i<shell_count();++i){const struct shell_command *c=shell_get(i);const char *cells[]={c->name,msg(c->description)};table_print(&table,cells);}
}
static void changed(void) {
    enum vfs_error e=settings_changed();if(e){ui_write(msg(M_STATUS_ERROR));ui_write(msg(M_SETTINGS_UNSAVED));ui_write(ui_vfs_error(e));ui_write(".\n");}
}
static bool number(const char *text,uint32_t *out,unsigned int base) {
    if(!*text)return false;
    uint64_t n=0;
    for(;*text;++text){unsigned int d=*text>='0' && *text<='9' ? (unsigned int)(*text-'0'):*text>='a' && *text<='f' ? (unsigned int)(*text-'a'+10):*text>='A' && *text<='F' ? (unsigned int)(*text-'A'+10):99;
        if(d>=base || n>(UINT32_MAX-d)/base)return false;
        n=n*base+d;}
    *out=(uint32_t)n;return true;
}
static void font_info(void) {
    const struct bitmap_font *font=console_font();struct text_style s=console_style();
    ui_write(msg(M_FONT_LABEL));ui_write(font->builtin ? "Terminus 4.49.1":font_file_path());ui_write("\n");
    ui_write(msg(M_FONT_DIMENSIONS));ui_number(font->width);ui_write("x");ui_number(font->height);ui_write("\n");
    ui_write(msg(M_FONT_GLYPHS));ui_number(font->count);ui_write("\n");ui_write(msg(M_FONT_SCALE));ui_number(s.scale);ui_write("\n");
    ui_write(msg(M_FONT_SPACING));ui_number(s.hspace);ui_write(" ");ui_number(s.vspace);ui_write("\n");
}
static void serial_color(const struct text_style *s) {
    char n[21];uint32_t colors[]={s->foreground,s->background};
    for(unsigned int i=0;i<2;++i){serial_write(i ? "\x1b[48;2;":"\x1b[38;2;");
        for(int shift=16;shift>=0;shift-=8){text_u64(n,(colors[i]>>shift)&255);serial_write(n);serial_write(shift ? ";":"m");}}
}
void ui_apply_serial_colors(void) {
    uint64_t flags=irq_save();struct text_style s=console_style();serial_color(&s);irq_restore(flags);
}
void ui_scroll(int amount) {
    console_scrollback(amount);static char text[16384];size_t bytes=console_scrollback_copy(text,sizeof text);
    serial_write("\n");serial_write(msg(M_SCROLL_TITLE));serial_write_n(text,bytes);serial_write("\n");
}
void ui_command(const struct shell_words *w) {
    const char *name=w->argv[0];const char *arg=w->argc>1 ? w->argv[1]:"";
    if(shell_equal(name,"keymap")) {
        if(!*arg){ui_write(msg(M_LAYOUT_CURRENT));ui_write(keyboard_layout_name(keyboard_get_layout()));ui_write("\n");ui_write(msg(M_LAYOUTS));return;}
        if(shell_equal(arg,"us"))keyboard_set_layout(KEYBOARD_US);else if(shell_equal(arg,"abnt2"))keyboard_set_layout(KEYBOARD_ABNT2);else{ui_usage(shell_find(name));return;}
        ui_write(msg(M_STATUS_OK));ui_write(msg(M_LAYOUT_SELECTED));ui_write(keyboard_layout_name(keyboard_get_layout()));ui_write("\n");changed();return;
    }
    if(shell_equal(name,"lang")) {
        if(*arg && !i18n_set(arg)){ui_error(msg(M_LOCALE_INVALID));return;}
        ui_write(msg(M_LOCALE_CURRENT));ui_write(i18n_name());ui_write("\n");if(*arg)changed();return;
    }
    if(shell_equal(name,"font")) {
        if(!*arg || shell_equal(arg,"info")){if(w->argc>2){ui_usage(shell_find(name));return;}font_info();return;}
        struct text_style s=console_style();bool ok=false;
        if(shell_equal(arg,"builtin") && w->argc==2){font_use_builtin();ok=true;}
        else if(shell_equal(arg,"load") && w->argc==3){if(font_load_file(w->argv[2])!=FONT_OK){ui_error(msg(M_FONT_ERROR));return;}ok=true;}
        else if(shell_equal(arg,"size") && w->argc==3 && number(w->argv[2],&s.scale,10))ok=console_configure(console_font(),&s);
        else if(shell_equal(arg,"spacing") && w->argc==4 && number(w->argv[2],&s.hspace,10) && number(w->argv[3],&s.vspace,10))ok=console_configure(console_font(),&s);
        if(!ok){ui_error(msg(M_STYLE_ERROR));ui_usage(shell_find(name));return;}ui_success(name);changed();return;
    }
    if(shell_equal(name,"color")) {
        struct text_style s=console_style();
        if(w->argc==1){char n[19];ui_write(msg(M_FOREGROUND));text_hex(n,s.foreground);ui_write(n);ui_write("\n");ui_write(msg(M_BACKGROUND));text_hex(n,s.background);ui_write(n);ui_write("\n");return;}
        if(w->argc!=3 || strlen(w->argv[1])!=6 || strlen(w->argv[2])!=6 || !number(w->argv[1],&s.foreground,16) || !number(w->argv[2],&s.background,16) || !console_configure(console_font(),&s)){ui_error(msg(M_STYLE_ERROR));return;}
        ui_apply_serial_colors();ui_success(name);changed();return;
    }
    if(shell_equal(name,"scroll")) {
        if(!*arg || shell_equal(arg,"up"))ui_scroll(12);
        else if(shell_equal(arg,"down"))ui_scroll(-12);
        else if(shell_equal(arg,"end"))console_scrollback_end();
        else if(shell_equal(arg,"clear"))console_clear();else ui_usage(shell_find(name));
        return;
    }
    if(shell_equal(name,"config")) {
        if(!*arg || shell_equal(arg,"show")) {
            if(w->argc>2){ui_usage(shell_find(name));return;}
            ui_write(msg(M_LAYOUT_CURRENT));ui_write(keyboard_layout_name(keyboard_get_layout()));ui_write("\n");ui_write(msg(M_LOCALE_CURRENT));ui_write(i18n_name());ui_write("\n");
            ui_write(msg(M_SETTING_PERSISTENT));ui_write(msg(settings_bound() ? M_YES:M_NO));ui_write("\n");ui_write(msg(M_SETTING_DIRTY));ui_write(msg(settings_dirty() ? M_YES:M_NO));ui_write("\n");
            ui_write(msg(M_SETTING_GENERATION));ui_number(settings_current()->generation);ui_write("\n");font_info();return;
        }
        enum vfs_error result=VFS_INVALID;
        if(shell_equal(arg,"save"))result=settings_save(w->argc>2 ? w->argv[2]:0);
        else if(shell_equal(arg,"load") && w->argc==3)result=settings_load(w->argv[2]);
        else if(shell_equal(arg,"reset") && w->argc==2){settings_reset();ui_apply_serial_colors();changed();ui_success(msg(M_SETTINGS_RESET));return;}
        if(result){ui_error(ui_vfs_error(result));ui_usage(shell_find(name));return;}
        ui_apply_serial_colors();ui_success(msg(shell_equal(arg,"load") ? M_SETTINGS_LOADED:M_SETTINGS_SAVED));
    }
}

const char *ui_elf_error(enum elf64_result value) {
    static const enum message_id ids[]={M_ERROR_ELF_0,M_ERROR_ELF_1,M_ERROR_ELF_2,M_ERROR_ELF_3,M_ERROR_ELF_4,M_ERROR_ELF_5,M_ERROR_ELF_6,M_ERROR_ELF_7,M_ERROR_ELF_8,M_ERROR_ELF_9,M_ERROR_ELF_10,M_ERROR_ELF_11,M_ERROR_ELF_12};
    return msg((unsigned int)value<sizeof ids/sizeof *ids ? ids[value]:M_ERROR_UNKNOWN);
}

const char *ui_fat_error(enum fat32_error value) {
    static const enum message_id ids[]={M_ERROR_FAT_0,M_ERROR_FAT_1,M_ERROR_FAT_2,M_ERROR_FAT_3,M_ERROR_FAT_4,M_ERROR_FAT_5,M_ERROR_FAT_6,M_ERROR_FAT_7,M_ERROR_FAT_8,M_ERROR_FAT_9,M_ERROR_FAT_10,M_ERROR_FAT_11};
    return msg((unsigned int)value<sizeof ids/sizeof *ids ? ids[value]:M_ERROR_UNKNOWN);
}
