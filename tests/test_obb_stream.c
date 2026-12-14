#include "bully_obb.h"
#include <assert.h>
#include <stdio.h>
int main(int argc,char **argv){
  assert(argc==2);
  FILE *f=fopen(argv[1],"wb");assert(f);
  assert(fwrite("123456789",1,9,f)==9);assert(fclose(f)==0);
  assert(bully_obb_verify_file(argv[1],9,0xcbf43926u)==0);
  assert(bully_obb_verify_file(argv[1],8,0xcbf43926u)!=0);
  assert(bully_obb_verify_file(argv[1],9,0xcbf43927u)!=0);
  assert(remove(argv[1])==0);
  assert(bully_obb_verify_file(argv[1],9,0xcbf43926u)!=0);
  puts("OBB streaming CRC tests passed");
  return 0;
}
