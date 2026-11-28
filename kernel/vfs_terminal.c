#include <i18n.h>
#include <vfs.h>
#include <ramfs.h>
#include <runtime.h>
#include <console.h>
#include <serial.h>
#include <io.h>
#include <log.h>
#include <table.h>
#include <ui.h>

static struct ramfs demo;
static bool demo_ready;
static void put(const char *p) { uint64_t f=irq_save(); console_write(p); serial_write(p); irq_restore(f); }
static void error(enum vfs_error e) { if(e) { put(msg(M_STATUS_ERROR));put("VFS: "); put(ui_vfs_error(e)); put(".\n"); } }
static void print_space(const char *path,const struct vfs_space *space,enum vfs_error e) {
    if(e) { log_info("df","%s: %s",path,ui_vfs_error(e)); return; }
    if(!space->free_known) log_info("df",msg(M_TEXT_S_TOTAL_LLU_BYTES_FREE_UNKNOWN_035CC4),path,(unsigned long long)space->total_bytes);
    else log_info("df",msg(M_TEXT_S_TOTAL_LLU_BYTES_FREE_LLU_BYTES_S_B8EC93),path,(unsigned long long)space->total_bytes,
        (unsigned long long)space->free_bytes,space->approximate ? msg(M_TEXT_ESTIMATE_A5143A):"");
}
bool vfs_terminal_command(unsigned int argc,char *const *argv) {
    if(!argc)return false;
    const char *name=argv[0],*args=argc>1 ? argv[1]:"";
    enum vfs_error e=VFS_OK;
    if(!strcmp(name,"pwd")) {
        char path[VFS_PATH_MAX]; e=vfs_getcwd(path,sizeof path); if(!e) { put(path); put("\n"); }
    } else if(!strcmp(name,"cd")) {
        for(const char *p=args;*p;++p) if(*p=='\\') {
            put(msg(M_TEXT_USE_IN_PATHS_FOR_EXAMPLE_CD_MNT_FA97D4)); return true;
        }
        e=vfs_chdir(*args ? args:"/");
    } else if(!strcmp(name,"mkdir")) {
        e=vfs_mkdir(args);
    } else if(!strcmp(name,"touch")) {
        e=vfs_touch(args);
    } else if(!strcmp(name,"ls")) {
        int fd; e=vfs_open(*args ? args:".",VFS_READ|VFS_OPEN_DIR,&fd);
        if(!e) {
            struct vfs_dirent entry; bool end=false,empty=true;
            while(!(e=vfs_readdir(fd,&entry,&end)) && !end) {
                empty=false;
                put(entry.name); put(entry.type==VFS_DIRECTORY ? "/\n":"\n");
            }
            if(!e && empty) put(msg(M_TEXT_EMPTY_DIRECTORY_3CFBB9));
            enum vfs_error closed=vfs_close(fd); if(!e) e=closed;
        }
    } else if(!strcmp(name,"cat")) {
        int fd; e=vfs_open(args,VFS_READ,&fd);
        if(!e) {
            char data[129];
            for(;;) {
                struct vfs_io r=vfs_read(fd,data,sizeof data-1); e=r.error;
                if(r.count) {
                    uint64_t flags=irq_save(); console_write_n(data,r.count);
                    serial_write_n(data,r.count);
                    irq_restore(flags);
                }
                if(e || !r.count) break;
            }
            enum vfs_error closed=vfs_close(fd); if(!e) e=closed;
        }
    } else if(!strcmp(name,"write") || !strcmp(name,"append")) {
        struct shell_words words={.argc=argc};for(unsigned int i=0;i<argc;++i)words.argv[i]=argv[i];
        char contents[SHELL_LINE];if(!shell_join(&words,2,contents,sizeof contents-1)){error(VFS_NAME_LONG);return true;}
        size_t bytes=strlen(contents);contents[bytes++]='\n';
        int fd; e=vfs_open(args,VFS_WRITE|VFS_CREATE|(!strcmp(name,"append") ? VFS_APPEND:VFS_TRUNCATE),&fd);
        if(!e) {
            struct vfs_io r=vfs_write(fd,contents,bytes); e=r.error;
            if(!e && r.count!=bytes) e=VFS_IO;
            enum vfs_error closed=vfs_close(fd); if(!e) e=closed;
        }
    } else if(!strcmp(name,"mount")) {
        if(!*args) {
            struct vfs_mount_info mounts[VFS_MOUNTS]; size_t count=vfs_mount_snapshot(mounts,VFS_MOUNTS);
            const struct table_column columns[]={{"FS",6,false},{msg(M_TEXT_MODE_AB06B3),4,false},{msg(M_TEXT_DISK_D4DF36),8,false},{msg(M_TEXT_PATH_4096A5),36,false}};
            struct text_table table; table_init(&table,columns,4); table_fit(&table,console_columns(),3); table_header(&table);
            for(size_t i=0;i<count && i<VFS_MOUNTS;++i) {
                const char *cells[]={mounts[i].type,mounts[i].read_only ? "RO":"RW",mounts[i].device[0] ? mounts[i].device:"RAM",mounts[i].path}; table_print(&table,cells);
            }
            return true;
        }
        if(!demo_ready) { ramfs_init(&demo); demo_ready=true; }
        e=vfs_mount(args,&demo.volume); if(!e) put(msg(M_TEXT_RAMFS_VOLUME_MOUNTED_685EBE));
    } else if(!strcmp(name,"umount")) {
        e=vfs_unmount(args); if(!e) put(msg(M_TEXT_VOLUME_SAFELY_UNMOUNTED_50843B));
    } else if(!strcmp(name,"rm") || !strcmp(name,"rmdir")) {
        e=vfs_remove(args,!strcmp(name,"rmdir"));
    } else if(!strcmp(name,"mv") || !strcmp(name,"cp") || !strcmp(name,"truncate")) {
        const char *second=argc>2 ? argv[2]:"";
        if(strcmp(name,"truncate")) {
            e=!strcmp(name,"cp") ? vfs_copy_file(args,second):vfs_rename(args,second);
        } else {
            uint64_t size=0;
            for(const char *p=second;*p;++p) {
                if(*p<'0' || *p>'9' || size>(UINT64_MAX-(unsigned int)(*p-'0'))/10) { put(msg(M_TEXT_INVALID_SIZE_F6027E)); return true; }
                size=size*10+(unsigned int)(*p-'0');
            }
            e=vfs_truncate(args,size);
        }
    } else if(!strcmp(name,"sync")) {
        e=*args ? vfs_sync(args):vfs_sync_all(); if(!e) put(msg(M_TEXT_DATA_AND_METADATA_SYNCHRONIZED_CD27DA));
    } else if(!strcmp(name,"df")) {
        if(*args) { struct vfs_space space; e=vfs_statvfs(args,&space); print_space(args,&space,e); return true; }
        struct vfs_mount_info mounts[VFS_MOUNTS]; size_t count=vfs_mount_snapshot(mounts,VFS_MOUNTS);
        const struct table_column columns[]={{"FS",6,false},{"TOTAL(B)",8,true},{msg(M_TEXT_FREE_B_8259E4),9,true},{"INFO",7,false},{msg(M_TEXT_MOUNT_A91FE8),32,false}};
        struct text_table table; table_init(&table,columns,5);
        for(size_t i=0;i<count && i<VFS_MOUNTS;++i) { char value[21]; text_u64(value,mounts[i].space.total_bytes); table_measure(&table,1,value); text_u64(value,mounts[i].space.free_bytes); table_measure(&table,2,value); }
        table_fit(&table,console_columns(),4); table_header(&table);
        for(size_t i=0;i<count && i<VFS_MOUNTS;++i) {
            char total[21],free[21]; text_u64(total,mounts[i].space.total_bytes); text_u64(free,mounts[i].space.free_bytes);
            const char *cells[]={mounts[i].type,mounts[i].error ? "?":total,mounts[i].space.free_known && !mounts[i].error ? free:"?",
                mounts[i].error ? msg(M_TEXT_ERROR_4BED12):mounts[i].space.approximate ? msg(M_TEXT_APPROX_215EF0):"",mounts[i].path}; table_print(&table,cells);
        }
        for(size_t i=0;i<count && i<VFS_MOUNTS;++i) if(mounts[i].error) print_space(mounts[i].path,&mounts[i].space,mounts[i].error);
    } else if(!strcmp(name,"vfsinfo")) {
        struct vfs_stats s; vfs_get_stats(&s);
        log_info("vfs",msg(M_TEXT_VFS_VOLUMES_U_PROCESSES_U_DESCRIPTORS_U_3FB9C1),s.mounts,s.sessions,s.descriptors);
    } else return false;
    error(e);
    if(!e && (!strcmp(name,"cd") || !strcmp(name,"mkdir") || !strcmp(name,"touch") || !strcmp(name,"write") || !strcmp(name,"append") || !strcmp(name,"rm") || !strcmp(name,"rmdir") || !strcmp(name,"mv") || !strcmp(name,"cp") || !strcmp(name,"truncate")))ui_success(name);
    return true;
}
