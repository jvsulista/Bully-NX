#include "bully_hal_tasks.h"
int bully_hal_tasks_push(BullyHalTasks *q,int32_t id,uint64_t now,int32_t delay){
 if(!q||q->count>=BHT_MAX)return -1;
 uint64_t ns=delay>0?(uint64_t)delay*1000000ull:0;
 if(UINT64_MAX-now<ns)return -1;
 q->tasks[q->count++]=(BullyHalTask){id,now+ns,q->order++};
 return 0;
}
int bully_hal_tasks_pop(BullyHalTasks *q,uint64_t now,int32_t *id){
 if(!q||!id||q->count>BHT_MAX)return -1;
 unsigned best=q->count;
 for(unsigned i=0;i<q->count;i++){
  const BullyHalTask *t=&q->tasks[i];
  if(t->due>now)continue;
  if(best==q->count||t->due<q->tasks[best].due||(t->due==q->tasks[best].due&&t->order<q->tasks[best].order))best=i;
 }
 if(best==q->count)return 0;
 *id=q->tasks[best].id;q->tasks[best]=q->tasks[--q->count];return 1;
}
