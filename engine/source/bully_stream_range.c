#include "bully_stream_range.h"
int bully_stream_range(int32_t size,int32_t offset,int32_t count){
  return size>=0&&offset>=0&&count>=0&&offset<=size&&count<=size-offset;
}
