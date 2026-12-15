#include "../src/gpu/constant_bank.h"
#include <cassert>
#include <array>
int main() {
  x360port::ConstantBank bank;
  std::array<uint32_t,1024> r{};
  uint32_t d[2] = {0,256};
  assert(bank.Update(r.data(),d)==1 && d[0]==0 && d[1]==256);
  d[0]=256;d[1]=0;
  assert(bank.Update(r.data(),d)==1 && d[0]==256 && d[1]==0);
  r[4*9+3]=0x80000000u;
  assert(bank.Update(r.data(),d)==2 && d[0]==9 && d[1]==10);
  r[4*200]=0x7fc00001u;
  assert(bank.Update(r.data(),d)==3 && d[0]==9 && d[1]==201);
  r[4*9+3]=0;
  assert(bank.Update(r.data(),d)==4 && d[0]==9 && d[1]==201);
  d[0]=256;d[1]=0;
  assert(bank.Update(r.data(),d)==4 && d[0]==256 && d[1]==0);
  r[1023]=1;
  assert(bank.Update(r.data(),d)==5 && d[0]==255 && d[1]==256);
}
