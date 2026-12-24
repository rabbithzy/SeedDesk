#include "decimal.hpp"
#include <cassert>
#include <iostream>
int main(){
 using namespace rng;
 Decimal d(L"-0.02",L".02",2);
 const wchar_t* values[]={L"-0.02",L"-0.01",L"0.00",L"0.01",L"0.02"};
 for(U i=0;i<5;i++)assert(d.sample([i]{return i+5;})==values[i]);
 S z(99,'0');
 Decimal tiny(L"0."+z+L"1",L"0."+z+L"2",100);
 assert(tiny.sample([]{return U(1);})==L"0."+z+L"2");
 Decimal wide(L"-"+S(32,'9'),S(32,'9'),100);
 assert(wide.format(wide.low)==L"-"+S(32,'9')+L"."+S(100,'0'));
 assert(wide.format(combine(wide.low,wide.delta,1))==S(32,'9')+L"."+S(100,'0'));
 U x=0;
 assert(generate(1,10,1,[&]{return x++;})[0]==7 && x==7);
 assert(generate(0,~U(0),1,[]{return ~U(0);})[0]==~U(0));
 assert(generate(42,42,1,[]{return U(1);})[0]==42);
 try{generate(4,3,1,[]{return U(0);});return 2;}catch(std::invalid_argument&){}
 if(available()){
 auto v=generate(1,100,100000,[]{return readSeed();});
 bool changed=false;
 for(auto n:v){assert(n>=1&&n<=100);changed|=n!=v.front();}
 assert(changed);std::cout<<"RDSEED"<<" passed 100000\n";
 }
}

