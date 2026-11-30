#include <graphics_assets.h>
#include <vfs.h>
#include <heap.h>
static void *allocate(void *context,size_t bytes) { (void)context;return kmalloc(bytes); }
static void release(void *context,void *memory) { (void)context;kfree(memory); }
static bool open_file(void *context,const char *path,uint64_t *handle,size_t *bytes) {
    (void)context;int fd=-1;if (vfs_open(path,VFS_READ,&fd)!=VFS_OK) return false;
    uint64_t size=0,position=0;
    if (vfs_seek(fd,0,VFS_SEEK_END,&size)!=VFS_OK || (uint64_t)(size_t)size!=size || vfs_seek(fd,0,VFS_SEEK_SET,&position)!=VFS_OK) { (void)vfs_close(fd);return false; }
    *handle=(uint64_t)fd;*bytes=(size_t)size;return true;
}
static bool read_file(void *context,uint64_t handle,void *buffer,size_t bytes,size_t *count) {
    (void)context;if (handle>INT32_MAX) return false;struct vfs_io r=vfs_read((int)handle,buffer,bytes);*count=r.count;return r.error==VFS_OK;
}
static bool close_file(void *context,uint64_t handle) { (void)context;return handle<=INT32_MAX && vfs_close((int)handle)==VFS_OK; }
static const struct gfx_asset_memory memory={allocate,release};
static const struct gfx_asset_files files={open_file,read_file,close_file};
enum gfx_asset_result gfx_font_load_vfs(struct gfx_font_resource *out,const char *path) { return gfx_font_load(out,path,&memory,&files,NULL); }
enum gfx_asset_result gfx_image_load_vfs(struct gfx_image_resource *out,const char *path) { return gfx_image_load(out,path,&memory,&files,NULL); }
