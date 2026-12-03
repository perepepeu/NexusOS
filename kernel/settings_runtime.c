#include <settings.h>
#include <font_file.h>
#include <console.h>
#include <fat32_internal.h>
#include <process.h>
#include <runtime.h>
#include <shell.h>
static struct terminal_settings current;
static bool initialized,dirty,bound;
static const struct block_device *device;
static uint64_t volume_start,volume_length;
static const char *const config_files[]={"NEXUS.CFG","NEXUS.BAK"};
static void init(void) { if(!initialized){settings_defaults(&current);initialized=true;} }
const struct terminal_settings *settings_current(void) { init();return &current; }
bool settings_bound(void) { return bound; }
bool settings_dirty(void) { return dirty; }
static bool join(const char *root,const char *file,char out[VFS_PATH_MAX]) {
    size_t n=strlen(root),m=strlen(file);if(n+m+2>VFS_PATH_MAX)return false;
    strcpy(out,root);if(n && out[n-1]!='/')out[n++]='/';strcpy(out+n,file);return true;
}
static bool read_record(const char *root,unsigned int slot,struct terminal_settings *out) {
    char path[VFS_PATH_MAX],text[2048];if(!join(root,config_files[slot],path))return false;
    struct vfs_stat st;if(vfs_stat_path(path,&st) || st.type!=VFS_FILE || !st.size || st.size>=sizeof text)return false;
    int fd;if(vfs_open(path,VFS_READ,&fd))return false;
    struct vfs_io r=vfs_read(fd,text,(size_t)st.size);enum vfs_error e=vfs_close(fd);
    return !e && !r.error && r.count==st.size && settings_decode(out,text,r.count);
}
static enum vfs_error write_file(const char *path,const void *bytes,size_t count) {
    int fd;enum vfs_error e=vfs_open(path,VFS_CREATE|VFS_WRITE|VFS_TRUNCATE,&fd);if(e)return e;
    for(size_t at=0;at<count;){size_t n=count-at;if(n>4096)n=4096;struct vfs_io r=vfs_write(fd,(const char *)bytes+at,n);if(r.error || r.count!=n){e=r.error ? r.error:VFS_IO;break;}at+=n;}
    enum vfs_error closed=vfs_close(fd);if(!e)e=closed;if(!e)e=vfs_sync(path);return e;
}
static bool apply(const struct terminal_settings *settings,const char *root) {
    if(settings->font_path[0]) {
        char path[VFS_PATH_MAX];if(strncmp(settings->font_path,"@/",2))return false;
        for(const char *p=settings->font_path+2;*p;++p)if(*p=='/')return false;
        if(!join(root,settings->font_path+2,path) || font_load_validated(path,&settings->style,settings->font_hash)!=FONT_OK)return false;
    } else {
        if(!console_configure(font_builtin(),&settings->style))return false;
        font_use_builtin();
    }
    (void)keyboard_set_layout(settings->layout);(void)i18n_set(settings->locale==LOCALE_PT_BR ? "pt-BR":"en-US");
    current=*settings;dirty=false;return true;
}
static bool load_root(const char *root) {
    struct terminal_settings records[2];bool valid[2]={read_record(root,0,&records[0]),read_record(root,1,&records[1])};
    unsigned int first=valid[1] && (!valid[0] || records[1].generation>records[0].generation) ? 1:0;
    for(unsigned int i=0;i<2;++i){unsigned int slot=first^i;if(valid[slot] && apply(&records[slot],root))return true;}
    return false;
}
static enum vfs_error root_for_path(const char *path,char root[VFS_PATH_MAX],const struct block_device **disk,bool writable,uint64_t *start,uint64_t *length) {
    char parent[VFS_PATH_MAX];struct vfs_stat st;
    if(!path || !*path)return VFS_INVALID;
    if(!vfs_stat_path(path,&st) && st.type==VFS_DIRECTORY){if(vfs_realpath(path,parent,sizeof parent))return VFS_INVALID;}
    else {
        size_t n=strlen(path);if(!n || n>=sizeof parent)return VFS_INVALID;strcpy(parent,path);
        char *base=parent;for(char *p=parent;*p;++p)if(*p=='/')base=p+1;
        if(!shell_equal(base,"NEXUS.CFG") && !shell_equal(base,"NEXUS.BAK"))return VFS_INVALID;
        if(base==parent)strcpy(parent,".");else if(base==parent+1)parent[1]=0;else base[-1]=0;
        char canonical[VFS_PATH_MAX];enum vfs_error e=vfs_realpath(parent,canonical,sizeof canonical);if(e)return e;strcpy(parent,canonical);
    }
    struct vfs_mount_info mounts[VFS_MOUNTS];size_t count=vfs_mount_snapshot(mounts,VFS_MOUNTS);
    for(size_t i=0;i<count && i<VFS_MOUNTS;++i)if(!strcmp(parent,mounts[i].path) && !strcmp(mounts[i].type,"fat32")) {
        if(writable && mounts[i].read_only)return VFS_READ_ONLY;
        for(size_t j=0;j<block_count();++j)if(!strcmp(block_get(j)->name,mounts[i].device)) {
            if(!fat32_runtime_range(mounts[i].volume,writable,start,length))return VFS_INVALID;
            strcpy(root,parent);*disk=block_get(j);return VFS_OK;
        }
    }
    return VFS_INVALID;
}
static enum vfs_error mount_bound(char root[VFS_PATH_MAX],bool *temporary) {
    struct vfs_mount_info mounts[VFS_MOUNTS];size_t n=vfs_mount_snapshot(mounts,VFS_MOUNTS);
    for(size_t i=0;i<n && i<VFS_MOUNTS;++i)if(!strcmp(mounts[i].device,device->name)) {
        uint64_t start,length;
        if(!mounts[i].read_only && fat32_runtime_range(mounts[i].volume,true,&start,&length) && start==volume_start && length==volume_length){strcpy(root,mounts[i].path);*temporary=false;return VFS_OK;}
    }
    enum vfs_error e=vfs_mkdir("/cfg");if(e && e!=VFS_EXISTS)return e;
    struct fat32 *f;enum fat32_error detail;e=fat32_mount_runtime(device,"/cfg",volume_start,volume_length,true,&f,&detail);
    if(e)return e;
    strcpy(root,"/cfg");*temporary=true;return VFS_OK;
}
enum vfs_error settings_save(const char *path) {
    init();process_preempt_disable();char root[VFS_PATH_MAX];bool temporary=false;const struct block_device *target=device;
    uint64_t start=volume_start,length=volume_length;enum vfs_error e;
    if(path && *path)e=root_for_path(path,root,&target,true,&start,&length);
    else e=bound ? mount_bound(root,&temporary):VFS_NOT_FOUND;
    if(e)goto done;
    struct terminal_settings previous[2];bool valid[2]={read_record(root,0,&previous[0]),read_record(root,1,&previous[1])};
    unsigned int newest=valid[1] && (!valid[0] || previous[1].generation>previous[0].generation) ? 1:0;
    uint64_t generation=valid[newest] ? previous[newest].generation:0;
    if(generation==UINT64_MAX){e=VFS_NO_SPACE;goto cleanup;}
    unsigned int slot=valid[newest] ? newest^1:0;
    /* A record may have decoded correctly while its font was damaged. Keep
     * the record actually restored at boot until the replacement is durable. */
    if(bound && target==device && start==volume_start && length==volume_length)
        for(unsigned int i=0;i<2;++i)if(valid[i] && previous[i].generation==current.generation)slot=i^1;
    struct terminal_settings next=current;next.generation=generation+1;next.style=console_style();next.layout=keyboard_get_layout();next.locale=i18n_locale();
    size_t font_bytes;const void *font_data=font_file_data(&font_bytes);char file[VFS_PATH_MAX];
    if(font_bytes) {
        const char *name=slot ? "NEXUS1.PSF":"NEXUS0.PSF";
        if(!join(root,name,file)){e=VFS_NAME_LONG;goto cleanup;}
        e=write_file(file,font_data,font_bytes);if(e)goto cleanup;
        strcpy(next.font_path,"@/");strcpy(next.font_path+2,name);next.font_hash=settings_hash(font_data,font_bytes);
    } else {next.font_path[0]=0;next.font_hash=0;}
    char record[2048];size_t bytes=settings_encode(&next,record,sizeof record);
    if(!bytes || !join(root,config_files[slot],file)){e=VFS_INVALID;goto cleanup;}
    e=write_file(file,record,bytes);
    if(!e){current=next;device=target;volume_start=start;volume_length=length;bound=true;dirty=false;}
cleanup:
    if(temporary){enum vfs_error closed=vfs_unmount(root);if(!e)e=closed;}
done:
    if(e)dirty=true;
    process_preempt_enable();return e;
}
enum vfs_error settings_changed(void) {
    init();current.layout=keyboard_get_layout();current.locale=i18n_locale();current.style=console_style();dirty=true;
    return bound ? settings_save(0):VFS_OK;
}
enum vfs_error settings_desktop_update(const struct desktop_preferences *preferences,enum locale_id locale) {
    if(!desktop_preferences_valid(preferences) || (unsigned int)locale>LOCALE_EN_US)return VFS_INVALID;
    init();
    if(!memcmp(&current.desktop,preferences,sizeof *preferences) && locale==i18n_locale() && !dirty)return bound ? VFS_OK:VFS_NOT_FOUND;
    current.desktop=*preferences;
    (void)i18n_set(locale==LOCALE_PT_BR ? "pt-BR":"en-US");
    enum vfs_error result=settings_changed();
    return !result && !bound ? VFS_NOT_FOUND:result;
}
enum vfs_error settings_load(const char *path) {
    init();process_preempt_disable();char root[VFS_PATH_MAX];const struct block_device *target;uint64_t start,length;
    enum vfs_error e=root_for_path(path,root,&target,false,&start,&length);
    if(!e){if(load_root(root)){device=target;volume_start=start;volume_length=length;bound=true;}else e=VFS_INVALID;}
    process_preempt_enable();return e;
}
void settings_reset(void) {
    init();font_use_builtin();struct terminal_settings defaults;settings_defaults(&defaults);(void)apply(&defaults,"");dirty=true;
}
static bool probe(const struct block_device *disk,uint64_t start,uint64_t length) {
    struct fat32 *f;enum fat32_error detail;
    if(fat32_mount_runtime(disk,"/cfg",start,length,false,&f,&detail))return false;
    bool found=load_root("/cfg");(void)vfs_unmount("/cfg");
    if(found){device=disk;volume_start=start;volume_length=length;bound=true;}
    return found;
}
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
void settings_boot(void) {
    init();process_preempt_disable();enum vfs_error e=vfs_mkdir("/cfg");if(e && e!=VFS_EXISTS){process_preempt_enable();return;}
    for(size_t i=0;i<block_count() && !bound;++i) {
        const struct block_device *d=block_get(i);if(probe(d,0,d->sectors))break;
        uint8_t sector[BLOCK_MAX_SECTOR];if(block_read(d,0,1,sector,sizeof sector).error || sector[510]!=0x55 || sector[511]!=0xaa)continue;
        for(unsigned int p=0;p<4 && !bound;++p){const uint8_t *entry=sector+446+p*16;if(entry[4]!=0x0b && entry[4]!=0x0c)continue;
            uint64_t start=r32(entry+8),length=r32(entry+12);if(start && length && start<d->sectors && length<=d->sectors-start)(void)probe(d,start,length);}
    }
    process_preempt_enable();
}
