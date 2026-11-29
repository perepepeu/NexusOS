#include <bootfs.h>
static const char *module_name(const struct boot_module *file) {
    if(file->name && file->name[0]) return file->name;
    if(!file->path) return 0;
    const char *name=file->path;
    for(size_t i=0;i<VFS_PATH_MAX;++i) {
        if(!file->path[i]) return name;
        if(file->path[i]=='/') name=file->path+i+1;
    }
    return 0;
}
void bootfs_populate(struct ramfs *fs,const struct boot_modules *response,struct bootfs_report *out) {
    if(!fs || !out) return;
    *out=(struct bootfs_report){0}; ramfs_init(fs);
    if(response && response->items) {
        out->truncated=response->truncated || response->count>BOOTFS_SCAN_MAX;
        for(uint64_t i=0;i<response->count && i<BOOTFS_SCAN_MAX;++i) {
            const struct boot_module *file=&response->items[i];
            if(file->invalid || file->size>BOOTFS_FILE_MAX ||
                ramfs_import_file(fs,module_name(file),file->address,(size_t)file->size)!=VFS_OK) ++out->rejected;
            else ++out->imported;
        }
    } else if(response && response->count) out->rejected=1;
    fs->volume.read_only=true;
}
