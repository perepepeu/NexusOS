#ifndef NEXUS_LIBGUI_H
#define NEXUS_LIBGUI_H
#include <graphics_text.h>
#include <gui_ipc_abi.h>

/* Public C API 1.0. Wire ABI remains NGP 0.1 + GUI_SURFACE (INT80 18..22).
 * Single-threaded, caller-owned storage; no allocation or display pointers.
 * Initialize one context/window per process. Never copy an active context. */
#define LG_API_VERSION 0x00010000u
enum { LG_WIDGETS=32,LG_TEXT=128,LG_EVENT_LIMIT=32 };
enum lg_kind { LG_LABEL,LG_BUTTON,LG_TEXTBOX,LG_PANEL,LG_CHECKBOX,LG_PROGRESS,LG_SCROLLBAR,LG_MENU,LG_SLIDER,LG_DIALOG };
enum lg_state { LG_NORMAL,LG_HOVER,LG_PRESSED,LG_DISABLED };
enum lg_event_type { LG_NONE,LG_ACTIVATE,LG_CHANGE,LG_CLOSE,LG_FOCUS,LG_REDRAW,LG_LOST };
struct lg_event { enum lg_event_type type;uint32_t widget;int32_t value; };
struct lg_theme {
    uint32_t background,panel,normal,hover,pressed,disabled,text,muted,accent,border,focus;
    uint32_t radius;
};
struct lg_widget {
    uint32_t id;enum lg_kind kind;struct gfx_rect rect;char text[LG_TEXT];
    int32_t value,maximum;size_t cursor;bool enabled,visible;
};
/* Negative errno results, exactly as the OS ABI. Callbacks must not reenter.
 * receive returns one immutable packet; surface_write copies bytes on success. */
struct lg_transport {
    int64_t (*open)(void *,struct gui_connection *);
    int64_t (*send)(void *,uint64_t,const struct gui_message *);
    int64_t (*receive)(void *,uint64_t,struct gui_packet *,uint64_t timeout_ms);
    int64_t (*close)(void *,uint64_t);
    int64_t (*create)(void *,uint64_t,uint32_t,uint32_t);
    int64_t (*write)(void *,uint64_t,size_t,const void *,uint32_t);
    int64_t (*commit)(void *,uint64_t);
    int64_t (*destroy)(void *,uint64_t);
};
typedef bool (*lg_draw_fn)(void *,struct gfx_context *);
struct lg_stripes;
struct lg_app {
    uint32_t version,bytes;struct lg_transport io;void *io_context;
    struct gui_connection connection;uint64_t server,window,surface,sequence,generation;
    struct gfx_surface canvas;struct lg_theme theme;struct lg_widget widgets[LG_WIDGETS];
    uint32_t count,focus,hover,capture,menu,modal,saved_focus;
    int32_t x,y;uint32_t outer_width,outer_height;uint8_t buttons;
    size_t upload;bool connected,opened,origin,focused,closed,dirty,publishing,hidden;
    lg_draw_fn draw;void *draw_context;
    uint32_t width,height;struct lg_stripes *stripes;
};
/* Opt-in bounded renderer. Snapshot and scratch are caller-owned. The callback
 * paints local pixels for [y,y+canvas.height), using immutable widget state.
 * It must be deterministic and must not send messages or mutate the snapshot. */
typedef bool (*lg_stripe_fn)(const struct lg_app *,struct gfx_context *,uint32_t y);
struct lg_stripes { struct lg_app frozen;lg_stripe_fn paint;size_t start,bytes; };
struct lg_theme lg_theme_dark(void);
bool lg_init(struct lg_app *,uint32_t version,uint32_t bytes,struct lg_transport,void *,void *pixels,size_t bytes_pixels,uint32_t width,uint32_t height);
bool lg_init_stripes(struct lg_app *,uint32_t version,uint32_t bytes,struct lg_transport,void *,void *scratch,size_t bytes_scratch,uint32_t width,uint32_t height,struct lg_stripes *,lg_stripe_fn);
int64_t lg_open(struct lg_app *,const char *title); /* Blocking create + initial geometry. */
int64_t lg_title(struct lg_app *,const char *);
int64_t lg_request_close(struct lg_app *); /* Asynchronous; wait for LG_CLOSE. */
int64_t lg_shutdown(struct lg_app *); /* Detaches endpoint, retires buffers. Idempotent. */
int64_t lg_process(struct lg_app *,const struct gui_packet *,struct lg_event *);
int64_t lg_next(struct lg_app *,uint64_t timeout_ms,struct lg_event *);
void lg_invalidate(struct lg_app *);
void lg_on_draw(struct lg_app *,lg_draw_fn,void *); /* Borrowed client canvas, only during paint. */
int64_t lg_present(struct lg_app *); /* 0=idle, positive=generation, -EAGAIN/-EBUSY=resume later. */
bool lg_paint(struct lg_app *); /* Local paint only, refuses while upload is pending. */
bool lg_set_theme(struct lg_app *,const struct lg_theme *);
bool lg_add(struct lg_app *,uint32_t id,enum lg_kind,struct gfx_rect,const char *);
const struct lg_widget *lg_get(const struct lg_app *,uint32_t id);
bool lg_text(struct lg_app *,uint32_t,const char *);
bool lg_value(struct lg_app *,uint32_t,int32_t value,int32_t maximum);
bool lg_enable(struct lg_app *,uint32_t,bool);
bool lg_show(struct lg_app *,uint32_t,bool);
bool lg_focus(struct lg_app *,uint32_t);
enum lg_state lg_state(const struct lg_app *,uint32_t);
bool lg_dialog(struct lg_app *,uint32_t,bool show); /* Modal overlay, Tab focus trap; Enter/Esc dismiss. */
/* Native INT80 adapter, linked only into user applications. */
struct lg_transport lg_native_transport(void);
#endif
