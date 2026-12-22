#ifndef ZCSR_OVERLAY_H
#define ZCSR_OVERLAY_H
/* zcsr_tools / zcsr_debug_overlay — native debug overlay window.
 * Renders ONLY: text, one bitmap image, up to 3 buttons. GDI/X11/Cocoa only.
 * 原生调试 overlay 窗口。只渲染文本、一张位图和最多三个按钮；仅支持 GDI/X11/Cocoa。 */
#include "zcsr/platform.h"
#include <stdbool.h>

typedef struct {
    const char* label;
    zcsr_rect   bounds;
    const char* click_signal; /* signal tag emitted on click */
} zcsr_button;

typedef struct zcsr_overlay zcsr_overlay; /* opaque */

zcsr_overlay* zcsr_overlay_create(zcsr_surface*);
void          zcsr_overlay_destroy(zcsr_overlay*);
void          zcsr_overlay_set_text(zcsr_overlay*, const char* utf8);
void          zcsr_overlay_set_bitmap(zcsr_overlay*, const unsigned char* rgba, int w, int h);
void          zcsr_overlay_set_buttons(zcsr_overlay*, const zcsr_button* buttons, int count); /* <=3 */
void          zcsr_overlay_render(zcsr_overlay*); /* single frame, target <1ms */
/* Hover shows item info; click returns bool only. Emits the button's click_signal on click. */
bool          zcsr_overlay_on_pointer(zcsr_overlay*, int x, int y, bool clicked);

#endif /* ZCSR_OVERLAY_H */
