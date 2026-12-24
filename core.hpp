#pragma once
#include <cstdint>
#include <stdexcept>
#include <vector>
#include <immintrin.h>
#ifdef _MSC_VER
#include <intrin.h>
#else
#include <cpuid.h>
#endif
namespace rng {
using U=uint64_t;

inline unsigned flags(unsigned leaf,int reg){
#ifdef _MSC_VER
 int a[4]; __cpuidex(a,leaf,0); return a[reg];
#else
 unsigned a[4]; __cpuid_count(leaf,0,a[0],a[1],a[2],a[3]);return a[reg];
#endif
}
inline bool available(){
 unsigned m=flags(0,0);
 return m>=7 && (flags(7,1)&(1u<<18));
}
#ifndef _MSC_VER
__attribute__((target("rdseed")))
#endif
inline U readSeed(){
 U v=0;
#if defined(__x86_64__) || defined(_M_X64)
 using Word=unsigned long long;
#else
 using Word=unsigned int;
#endif
 for(unsigned shift=0;shift<64;shift+=sizeof(Word)*8){
  Word w=0;
  for(int i=0;;++i){
#if defined(__x86_64__) || defined(_M_X64)
   if(_rdseed64_step(&w)) break;
#else
   if(_rdseed32_step(&w)) break;
#endif
   if(i>=4095) throw std::runtime_error("CPU busy");
   _mm_pause();
  }
  v|=U(w)<<shift;
 }
 return v;
}
// Rejection sampling. A wrapped span of zero represents all 2^64 values.
template<class Next> std::vector<U> generate(U low,U high,unsigned count,Next next){
 if(low>high||!count||count>100000) throw std::invalid_argument("range");
 U span=high-low+1, threshold=span?(U(0)-span)%span:0;
 std::vector<U> out; out.reserve(count);
 while(out.size()<count){
  U x=next();
  if(x>=threshold) out.push_back(span?low+x%span:x);
 }
 return out;
}
}

