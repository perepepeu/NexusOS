#ifndef NEXUS_DESKTOP_ABI_H
#define NEXUS_DESKTOP_ABI_H
#include <stdbool.h>
#include <stdint.h>
/* NGP 0.1 extension, no pointers and no new syscall. Query is read-only;
 * applying preferences additionally requires the supervisor's settings PID. */
enum { DESKTOP_QUERY,DESKTOP_APPLY };
enum { DESKTOP_PREFS,DESKTOP_INFO,DESKTOP_CLOCK,DESKTOP_RESULT };
struct desktop_preferences { uint32_t wallpaper,animations,duration_ms,magnify; };
static inline struct desktop_preferences desktop_defaults(void) { return (struct desktop_preferences){0,1,250,1}; }
static inline bool desktop_preferences_valid(const struct desktop_preferences *p) { return p && p->wallpaper<=2 && p->animations<=1 && p->duration_ms<=5000 && p->magnify<=1; }
#endif
