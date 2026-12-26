#include "GUI_RenderControl.h"
static GUI_RenderGuard guard;
void GUI_RenderSetGuard(GUI_RenderGuard fn){guard=fn;}
bool GUI_RenderContinue(void){return !guard||guard();}
