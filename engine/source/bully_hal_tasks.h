#ifndef BULLY_HAL_TASKS_H
#define BULLY_HAL_TASKS_H
#include <stdint.h>
#define BHT_MAX 256
typedef struct {int32_t id;uint64_t due;uint64_t order;} BullyHalTask;
typedef struct {BullyHalTask tasks[BHT_MAX];unsigned count;uint64_t order;} BullyHalTasks;
int bully_hal_tasks_push(BullyHalTasks*,int32_t id,uint64_t now,int32_t delay_ms);
int bully_hal_tasks_pop(BullyHalTasks*,uint64_t now,int32_t *id);
#endif
