#pragma once
#include "core.hpp"
#include <string>
namespace rng {
using S=std::wstring;
inline void require(bool ok){if(!ok)throw std::invalid_argument("decimal");}
inline S combine(S a,const S& b,int sign){
 int carry=0;
 for(size_t i=a.size();i-->0;){
  int v=a[i]-48+sign*(b[i]-48)+carry;
  carry=v<0?-1:v/10;
  a[i]=wchar_t(48+v-10*carry);
 }
 return a;
}
// Encode values by offsetting the scaled integer by 10^(32+places).
struct Decimal {
 unsigned places;
 S origin,low,delta;
 size_t first;
 S encode(S s) const{
  bool neg=s[0]=='-';
  if(neg||s[0]=='+')s.erase(0,1);
  size_t dot=s.find('.');
  S whole=s.substr(0,dot),frac=dot==S::npos?L"":s.substr(dot+1);
  require(!whole.empty()||!frac.empty());
  require((whole+frac).find_first_not_of(L"0123456789")==S::npos);
  while(frac.size()>places&&frac.back()=='0')frac.pop_back();
  require(whole.size()<=32&&frac.size()<=places);
  frac.resize(places,'0');
  return combine(origin,S(33-whole.size(),'0')+whole+frac,neg?-1:1);
 }
 Decimal(S a,S b,unsigned p):places(p){
  require(p<=100);
  origin=L"1"+S(32+p,'0');low=encode(a);S high=encode(b);
  require(low<=high);
  delta=combine(high,low,-1);first=delta.find_first_not_of('0');
 }
 S format(const S& v)const{
  bool neg=v<origin;
  S s=neg?combine(origin,v,-1):combine(v,origin,-1);
  s.erase(0,std::min(s.find_first_not_of('0'),s.size()-places-1));
  if(places)s.insert(s.size()-places,1,'.');
  return neg?L"-"+s:s;
 }
 template<class Next> S sample(Next next)const{
  if(first==S::npos)return format(low);
  S x(delta.size(),'0');
  // Uniform rectangular proposal, then reject the excess above delta.
  do{
   for(size_t i=first;i<x.size();){
    size_t end=std::min(i+18,x.size());
    U bound=i==first?delta[i]-47:10;
    for(size_t j=i+1;j<end;++j)bound*=10;
    U r,threshold=(U(0)-bound)%bound;
    do{r=next();}while(r<threshold);
    r%=bound;
    for(size_t j=end;j-->i;){x[j]=wchar_t(48+r%10);r/=10;}
    i=end;
   }
  }while(x>delta);
  return format(combine(low,x,1));
 }
};
}
