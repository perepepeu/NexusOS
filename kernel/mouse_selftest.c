#include <mouse.h>
#include <keyboard.h>
#include <hal/time.h>
#include <process.h>
#include <log.h>
#include <panic.h>
#include <table.h>
void mouse_selftest(void) {
    struct mouse_info original;mouse_snapshot(&original);KASSERT(original.ready);
    KASSERT(mouse_set_bounds(64,48));struct mouse_event event;
    while (mouse_read(&event)) {}
    struct mouse_info current;mouse_snapshot(&current);
    log_info("test","Mouse test: ready id=%u bounds=64x48 x=%u y=%u.",(unsigned int)current.protocol,(unsigned int)current.x,(unsigned int)current.y);
    uint64_t start=hal_time_ticks();bool finished=false;
    while (!finished && hal_time_ticks()-start<1200) {
        while (mouse_read(&event)) {
            mouse_snapshot(&current);
            char dx[21],dy[21],wheel[21];text_i64(dx,event.dx);text_i64(dy,event.dy);text_i64(wheel,event.wheel);
            log_info("test","Mouse event: seq=%llu x=%u y=%u dx=%s dy=%s wheel=%s buttons=%u changed=%u flags=%u irq=%llu",
                (unsigned long long)event.sequence,(unsigned int)event.x,(unsigned int)event.y,dx,dy,wheel,
                (unsigned int)event.buttons,(unsigned int)event.changed,(unsigned int)event.flags,(unsigned long long)current.irq_count);
        }
        struct key_event key;while (keyboard_read(&key)) if (key.keycode==0x58 && key.pressed) finished=true;
        if (!finished) process_sleep(1);
    }
    mouse_snapshot(&current);KASSERT(finished && current.irq_count && !current.dropped);
    log_info("test","Mouse test: done irq=%llu dropped=%llu desync=%llu.",(unsigned long long)current.irq_count,
        (unsigned long long)current.dropped,(unsigned long long)current.desync);
    KASSERT(mouse_set_bounds(original.width,original.height));
}
