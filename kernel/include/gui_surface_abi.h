#ifndef NEXUS_GUI_SURFACE_ABI_H
#define NEXUS_GUI_SURFACE_ABI_H
#include <stdint.h>
enum gui_surface_operation { GUI_SURFACE_CREATE,GUI_SURFACE_WRITE,GUI_SURFACE_COMMIT,GUI_SURFACE_DESTROY };
struct gui_surface_request {
    uint64_t window,handle,offset,buffer;
    uint32_t width,height,bytes,reserved;
    uint64_t generation,reserved2;
};
_Static_assert(sizeof(struct gui_surface_request)==64,"surface copy ABI");
#endif
