#include <font_file.h>
#include <console.h>
#include <vfs.h>
#include <heap.h>
#include <process.h>
#include <runtime.h>
#include <settings.h>
static struct bitmap_font slots[2];
static unsigned int selected;
static void *owned_data;static struct font_alias *owned_index;
static char source_path[VFS_PATH_MAX];
static enum font_result install(void *data,size_t bytes,const char *path,const struct text_style *override) {
    unsigned int next=selected^1;struct bitmap_font candidate;
    enum font_result result=psf2_open(&candidate,data,bytes);if(result){kfree(data);return result;}
    struct font_alias *index=candidate.alias_count ? kmalloc(candidate.alias_count*sizeof *index):0;
    if(candidate.alias_count && !index){kfree(data);return FONT_MEMORY;}
    result=psf2_index(&candidate,index,candidate.alias_count);if(result){kfree(index);kfree(data);return result;}
    slots[next]=candidate;struct text_style style=override ? *override:console_style();
    if(!console_configure(&slots[next],&style)){kfree(index);kfree(data);return FONT_LIMIT;}
    void *old_data=owned_data;struct font_alias *old_index=owned_index;
    owned_data=data;owned_index=index;selected=next;
    size_t n=path ? strlen(path):0;if(n>=sizeof source_path)n=sizeof source_path-1;
    if(n)memcpy(source_path,path,n);
    source_path[n]=0;
    kfree(old_index);kfree(old_data);return FONT_OK;
}
enum font_result font_load_memory(const void *bytes,size_t count,const char *path) {
    if(!bytes || !count || count>FONT_FILE_MAX)return FONT_ARGUMENT;
    process_preempt_disable();void *data=kmalloc(count);
    if(!data){process_preempt_enable();return FONT_MEMORY;}
    memcpy(data,bytes,count);enum font_result r=install(data,count,path,0);process_preempt_enable();return r;
}
static enum font_result load_file(const char *path,const struct text_style *style,bool check,uint32_t hash) {
    process_preempt_disable();struct vfs_stat st;enum font_result result=FONT_IO;int fd=-1;void *data=0;
    if(vfs_stat_path(path,&st) || st.type!=VFS_FILE)goto done;
    if(st.size<32 || st.size>FONT_FILE_MAX){result=FONT_LIMIT;goto done;}
    if(vfs_open(path,VFS_READ,&fd))goto done;
    data=kmalloc((size_t)st.size);if(!data){result=FONT_MEMORY;goto done;}
    for(size_t at=0;at<st.size;){size_t n=st.size-at;if(n>4096)n=4096;struct vfs_io r=vfs_read(fd,(char *)data+at,n);if(r.error || !r.count)goto done;at+=r.count;}
    if(vfs_close(fd))goto done;
    fd=-1;
    if(check && settings_hash(data,(size_t)st.size)!=hash){result=FONT_FORMAT;goto done;}
    result=install(data,(size_t)st.size,path,style);data=0;
done:
    if(fd>=0)(void)vfs_close(fd);
    kfree(data);process_preempt_enable();return result;
}
enum font_result font_load_file(const char *path) { return load_file(path,0,false,0); }
enum font_result font_load_validated(const char *path,const struct text_style *style,uint32_t hash) { return load_file(path,style,true,hash); }
void font_use_builtin(void) {
    process_preempt_disable();struct text_style style=console_style();
    if(!console_configure(font_builtin(),&style)){style.scale=1;style.hspace=style.vspace=0;(void)console_configure(font_builtin(),&style);}
    kfree(owned_index);kfree(owned_data);owned_data=0;owned_index=0;source_path[0]=0;process_preempt_enable();
}
const void *font_file_data(size_t *bytes) { *bytes=owned_data ? slots[selected].file_bytes:0;return owned_data; }
const char *font_file_path(void) { return source_path; }
