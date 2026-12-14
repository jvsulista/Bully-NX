#ifndef BULLY_HAL_INPUT_H
#define BULLY_HAL_INPUT_H
#include "so_util.h"
int bully_hal_input_prepare(so_module*);
int bully_hal_input_poll(void);
void bully_hal_cursor_draw(void);
#endif
