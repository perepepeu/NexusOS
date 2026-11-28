#include <vfs.h>
#include <ramfs.h>
#include <runtime.h>
#include <console.h>
#include <serial.h>
#include <io.h>
#include <log.h>
#include <table.h>

static struct ramfs demo;
static bool demo_ready;
static void put(const char *p) { uint64_t f=irq_save(); console_write(p); serial_write(p); irq_restore(f); }
static void error(enum vfs_error e) { if(e) { put("VFS: "); put(vfs_error_name(e)); put(".\n"); } }
static bool single(const char *s) { while(*s) { if(*s==' ' || *s=='\t') return false; ++s; } return true; }
static void print_space(const char *path,const struct vfs_space *space,enum vfs_error e) {
    if(e) { log_info("df","%s: %s",path,vfs_error_name(e)); return; }
    if(!space->free_known) log_info("df","%s: total=%llu bytes; livres=desconhecido",path,(unsigned long long)space->total_bytes);
    else log_info("df","%s: total=%llu bytes; livres=%llu bytes%s",path,(unsigned long long)space->total_bytes,
        (unsigned long long)space->free_bytes,space->approximate ? " (estimativa)":"");
}
bool vfs_terminal_command(const char *name,const char *args) {
    enum vfs_error e=VFS_OK;
    if(!strcmp(name,"pwd")) {
        if(*args) { put("Uso: pwd\n"); return true; }
        char path[VFS_PATH_MAX]; e=vfs_getcwd(path,sizeof path); if(!e) { put(path); put("\n"); }
    } else if(!strcmp(name,"cd")) {
        if(!single(args)) { put("Uso: cd [CAMINHO]\n"); return true; }
        for(const char *p=args;*p;++p) if(*p=='\\') {
            put("Use / nos caminhos, por exemplo: cd /mnt.\n"); return true;
        }
        e=vfs_chdir(*args ? args:"/");
    } else if(!strcmp(name,"mkdir")) {
        if(!*args || !single(args)) { put("Uso: mkdir CAMINHO\n"); return true; }
        e=vfs_mkdir(args);
    } else if(!strcmp(name,"touch")) {
        if(!*args || !single(args)) { put("Uso: touch CAMINHO\n"); return true; }
        e=vfs_touch(args);
    } else if(!strcmp(name,"ls")) {
        if(!single(args)) { put("Uso: ls [CAMINHO]\n"); return true; }
        int fd; e=vfs_open(*args ? args:".",VFS_READ|VFS_OPEN_DIR,&fd);
        if(!e) {
            struct vfs_dirent entry; bool end=false,empty=true;
            while(!(e=vfs_readdir(fd,&entry,&end)) && !end) {
                empty=false;
                put(entry.name); put(entry.type==VFS_DIRECTORY ? "/\n":"\n");
            }
            if(!e && empty) put("(diretorio vazio)\n");
            enum vfs_error closed=vfs_close(fd); if(!e) e=closed;
        }
    } else if(!strcmp(name,"cat")) {
        if(!*args || !single(args)) { put("Uso: cat CAMINHO\n"); return true; }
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
        size_t n=0; while(args[n] && args[n]!=' ' && args[n]!='\t') ++n;
        if(!n || n>=VFS_PATH_MAX || !args[n]) { put("Uso: write|append CAMINHO TEXTO\n"); return true; }
        char path[VFS_PATH_MAX]; memcpy(path,args,n); path[n]=0;
        const char *text=args+n; while(*text==' ' || *text=='\t') ++text;
        char contents[128]; size_t bytes=strlen(text);
        if(bytes+1>sizeof contents) { put("Texto grande demais.\n"); return true; }
        memcpy(contents,text,bytes); contents[bytes++]='\n';
        int fd; e=vfs_open(path,VFS_WRITE|VFS_CREATE|(!strcmp(name,"append") ? VFS_APPEND:VFS_TRUNCATE),&fd);
        if(!e) {
            struct vfs_io r=vfs_write(fd,contents,bytes); e=r.error;
            if(!e && r.count!=bytes) e=VFS_IO;
            enum vfs_error closed=vfs_close(fd); if(!e) e=closed;
        }
    } else if(!strcmp(name,"mount")) {
        if(!*args) {
            struct vfs_mount_info mounts[VFS_MOUNTS]; size_t count=vfs_mount_snapshot(mounts,VFS_MOUNTS);
            const struct table_column columns[]={{"FS",6,false},{"MODO",4,false},{"DISCO",8,false},{"CAMINHO",36,false}};
            struct text_table table; table_init(&table,columns,4); table_fit(&table,console_columns(),3); table_header(&table);
            for(size_t i=0;i<count && i<VFS_MOUNTS;++i) {
                const char *cells[]={mounts[i].type,mounts[i].read_only ? "RO":"RW",mounts[i].device[0] ? mounts[i].device:"RAM",mounts[i].path}; table_print(&table,cells);
            }
            return true;
        }
        if(!single(args)) { put("Uso: mount DIRETORIO (volume RAMFS de demonstracao)\n"); return true; }
        if(!demo_ready) { ramfs_init(&demo); demo_ready=true; }
        e=vfs_mount(args,&demo.volume); if(!e) put("Volume RAMFS montado.\n");
    } else if(!strcmp(name,"umount")) {
        if(!*args || !single(args)) { put("Uso: umount DIRETORIO\n"); return true; }
        e=vfs_unmount(args); if(!e) put("Volume desmontado com seguranca.\n");
    } else if(!strcmp(name,"rm") || !strcmp(name,"rmdir")) {
        if(!*args || !single(args)) { put("Uso: rm|rmdir CAMINHO\n"); return true; }
        e=vfs_remove(args,!strcmp(name,"rmdir"));
    } else if(!strcmp(name,"mv") || !strcmp(name,"cp") || !strcmp(name,"truncate")) {
        char buffer[VFS_PATH_MAX]; size_t bytes=strlen(args);
        if(!bytes || bytes>=sizeof buffer) { put("Uso: mv ORIGEM DESTINO | truncate CAMINHO [BYTES]\n"); return true; }
        memcpy(buffer,args,bytes+1); char *second=buffer;
        while(*second && *second!=' ' && *second!='\t') ++second;
        if(*second) *second++=0;
        while(*second==' ' || *second=='\t') ++second;
        if(!single(second)) { put("Argumentos demais.\n"); return true; }
        if(strcmp(name,"truncate")) {
            if(!*second) { put("Uso: mv|cp ORIGEM DESTINO\n"); return true; }
            e=!strcmp(name,"cp") ? vfs_copy_file(buffer,second):vfs_rename(buffer,second);
        } else {
            uint64_t size=0;
            for(char *p=second;*p;++p) {
                if(*p<'0' || *p>'9' || size>(UINT64_MAX-(unsigned int)(*p-'0'))/10) { put("Tamanho invalido.\n"); return true; }
                size=size*10+(unsigned int)(*p-'0');
            }
            e=vfs_truncate(buffer,size);
        }
    } else if(!strcmp(name,"sync")) {
        if(!single(args)) { put("Uso: sync [CAMINHO]\n"); return true; }
        e=*args ? vfs_sync(args):vfs_sync_all(); if(!e) put("Dados e metadados sincronizados.\n");
    } else if(!strcmp(name,"df")) {
        if(!single(args)) { put("Uso: df [CAMINHO]\n"); return true; }
        if(*args) { struct vfs_space space; e=vfs_statvfs(args,&space); print_space(args,&space,e); return true; }
        struct vfs_mount_info mounts[VFS_MOUNTS]; size_t count=vfs_mount_snapshot(mounts,VFS_MOUNTS);
        const struct table_column columns[]={{"FS",6,false},{"TOTAL(B)",8,true},{"LIVRES(B)",9,true},{"INFO",7,false},{"MONTAGEM",32,false}};
        struct text_table table; table_init(&table,columns,5);
        for(size_t i=0;i<count && i<VFS_MOUNTS;++i) { char value[21]; text_u64(value,mounts[i].space.total_bytes); table_measure(&table,1,value); text_u64(value,mounts[i].space.free_bytes); table_measure(&table,2,value); }
        table_fit(&table,console_columns(),4); table_header(&table);
        for(size_t i=0;i<count && i<VFS_MOUNTS;++i) {
            char total[21],free[21]; text_u64(total,mounts[i].space.total_bytes); text_u64(free,mounts[i].space.free_bytes);
            const char *cells[]={mounts[i].type,mounts[i].error ? "?":total,mounts[i].space.free_known && !mounts[i].error ? free:"?",
                mounts[i].error ? "erro":mounts[i].space.approximate ? "estim.":"",mounts[i].path}; table_print(&table,cells);
        }
        for(size_t i=0;i<count && i<VFS_MOUNTS;++i) if(mounts[i].error) print_space(mounts[i].path,&mounts[i].space,mounts[i].error);
    } else if(!strcmp(name,"vfsinfo")) {
        if(*args) { put("Uso: vfsinfo\n"); return true; }
        struct vfs_stats s; vfs_get_stats(&s);
        log_info("vfs","VFS: volumes=%u processos=%u descritores=%u",s.mounts,s.sessions,s.descriptors);
    } else return false;
    error(e); return true;
}
