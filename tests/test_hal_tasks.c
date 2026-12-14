#include "bully_hal_tasks.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 BullyHalTasks q={0};int32_t id;
 assert(!bully_hal_tasks_push(&q,1,0,30));
 assert(!bully_hal_tasks_push(&q,2,0,5));
 assert(!bully_hal_tasks_push(&q,3,0,5));
 assert(!bully_hal_tasks_push(&q,4,0,-1));
 assert(bully_hal_tasks_pop(&q,0,&id)==1&&id==4);
 assert(!bully_hal_tasks_pop(&q,4999999,&id));
 assert(bully_hal_tasks_pop(&q,5000000,&id)==1&&id==2);
 assert(bully_hal_tasks_pop(&q,5000000,&id)==1&&id==3);
 assert(bully_hal_tasks_pop(&q,30000000,&id)==1&&id==1);
 assert(!bully_hal_tasks_pop(&q,30000000,&id));
 for(int i=0;i<BHT_MAX;i++)assert(!bully_hal_tasks_push(&q,i,0,0));
 assert(bully_hal_tasks_push(&q,256,0,0)==-1);
 puts("HAL runnable delay, FIFO and queue bounds passed");return 0;
}
