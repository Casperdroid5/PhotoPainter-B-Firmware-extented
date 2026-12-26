#ifndef GUI_RENDER_CONTROL_H
#define GUI_RENDER_CONTROL_H
#include <stdbool.h>
/* Optional cooperative cancellation; normal display has no callback.
 * Only one synchronous renderer is used at a time. */
typedef bool (*GUI_RenderGuard)(void);
void GUI_RenderSetGuard(GUI_RenderGuard guard);
bool GUI_RenderContinue(void);
#endif
