#include <thread>
#include <atomic>
#include <chrono>
#include <array>
using Clock=chrono::steady_clock;
struct Stats{
 uint64_t hits=0,miss=0,ones=0,bins[16]={};
 double seconds=0;
};
Stats stages[2];
int durationSec=3;
int workers=max(1u,min(8u,thread::hardware_concurrency()));
bool bench=false,running=false;
int phase=0;
HWND perf,runBtn;
atomic<bool> cancelRun{false},finished{false};
thread coordinator;
Clock::time_point started;
wstring note=L"每组 3 秒，统计 32 位 RDSEED 的实际读取表现。";
void stopRun(){
 cancelRun=true;
 if(coordinator.joinable())coordinator.join();
 KillTimer(win,42);running=false;SetWindowText(runBtn,L"开始测试");
}
void beginPhase(){
 finished=false;cancelRun=false;running=true;
 SetWindowText(runBtn,L"停止测试");
 started=Clock::now();
 int n=phase?workers:1;
 try{
 coordinator=thread([n]{
  array<Stats,8> samples{};
  array<thread,8> pool;
  atomic<bool> goNow{false};
  Clock::time_point start;
  try{
   for(int j=0;j<n;j++)pool[j]=thread([&,j]{
    Stats s;
    while(!goNow.load())this_thread::yield();
    while(!cancelRun&&Clock::now()-start<chrono::seconds(durationSec)){
     for(int k=0;k<128;k++){
      unsigned x;
      if(_rdseed32_step(&x)){
       ++s.hits;++s.bins[x>>28];
       x-=((x>>1)&0x55555555u);
       x=(x&0x33333333u)+((x>>2)&0x33333333u);
       s.ones+=(((x+(x>>4))&0x0f0f0f0fu)*0x01010101u)>>24;
      }else{++s.miss;_mm_pause();}
     }
    }
    s.seconds=chrono::duration<double>(Clock::now()-start).count();
    samples[j]=s;
   });
  }catch(...){cancelRun=true;}
  start=Clock::now();goNow=true;
  for(auto& t:pool)if(t.joinable())t.join();
  Stats total;
  for(auto& s:samples){
   total.seconds=max(total.seconds,s.seconds);total.hits+=s.hits;total.miss+=s.miss;total.ones+=s.ones;
   for(int j=0;j<16;j++)total.bins[j]+=s.bins[j];
  }
  stages[phase]=total;finished=true;
 });
 if(!SetTimer(win,42,120,nullptr))throw runtime_error("timer");
 }catch(...){stopRun();note=L"启动失败，请稍后重试。";}
}
void tick(){
 if(running&&finished){
  bool failed=cancelRun;stopRun();
  if(failed){stages[phase]={};note=L"无法启动测试线程。";}
  else if(!phase&&workers>1){phase=1;beginPhase();}
  else note=L"测试完成。分布仅供观察，不能证明随机性。";
 }
 InvalidateRect(win,nullptr,FALSE);
}
wstring value(double x,const wchar_t* suffix,int digits=2){
 wchar_t buf[72];swprintf_s(buf,L"%.*f%s",digits,x,suffix);return buf;
}
void dashboard(HDC d,int l,int w){
 auto white=GetSysColor(COLOR_WINDOW),edge=GetSysColor(COLOR_3DLIGHT);
 label(d,L"性能测试",l,13,240,46,title);
 label(d,ok?L"●   RDSEED 可用":L"RDSEED 不可用",l+w-180,17,180,40,captionFont,DT_RIGHT);
 box(d,l,72,w,178,white,edge,18);
 int colW=(w-36)/5;
 const wchar_t* headers[]={L"线程数",L"吞吐量",L"成功次数 / 秒",L"成功率",L"失败率"};
 for(int i=0;i<5;i++)label(d,headers[i],l+18+i*colW,83,colW,26,captionFont);
 for(int i=0;i<2;i++){
  int y=114+i*37;
  label(d,i?to_wstring(workers)+L" 线程":L"单线程",l+18,y,colW,32,normal);
  bool busy=running&&i==phase;
  wstring cells[4]={busy?L"测试中…":L"—",L"—",L"—",L"—"};
  if(!busy&&stages[i].seconds){
   auto& s=stages[i];double rate=s.hits/s.seconds;
   cells[0]=value(rate*32/1e6,L" Mbps");
   cells[1]=value(rate,L"",0);
   cells[2]=value(100.*s.hits/(s.hits+s.miss),L"%");
   cells[3]=value(100.*s.miss/(s.hits+s.miss),L"%");
  }
  for(int j=0;j<4;j++)label(d,cells[j],l+18+(j+1)*colW,y,colW,32,captionFont);
 }
 wstring msg=running?(phase?L"多线程  ·  ":L"单线程  ·  ")+value(min(double(durationSec),chrono::duration<double>(Clock::now()-started).count()),L"",1)+L" / "+to_wstring(durationSec)+L" 秒":note;
 label(d,ok?msg:L"当前 CPU 未提供 RDSEED。",l+18,196,w-180,38,captionFont);
 box(d,l,263,w,H-318,white,edge,18);
 label(d,L"样本分布",l+18,273,130,32,big);
 Stats all;
 for(int i=0;i<2;i++)if(!running||i!=phase){
  all.hits+=stages[i].hits;all.ones+=stages[i].ones;
  for(int j=0;j<16;j++)all.bins[j]+=stages[i].bins[j];
 }
 if(all.hits){
  double ones=100.*all.ones/(32.*all.hits);
  label(d,L"0 占比  "+value(100-ones,L"%",3)+L"      1 占比  "+value(ones,L"%",3),l+135,273,w-153,32,captionFont,DT_RIGHT);
  int base=H-90,step=(w-36)/16;
  auto peak=*max_element(all.bins,all.bins+16);
  for(int j=0;j<16;j++){
   int x=l+18+j*step,h=int((base-319)*double(all.bins[j])/peak);
   if(h)box(d,x+3,base-h,step-6,h,ink,ink,4);
   label(d,wstring(1,L"0123456789ABCDEF"[j]),x,base+2,step,26,captionFont,DT_CENTER);
  }
 }else label(d,running?L"本组结束后显示统计结果":L"暂无成功样本",l,306,w,H-365,normal,DT_CENTER);
 label(d,L"按每个 32 位样本的最高 4 位分组，柱高表示已完成各组的合计次数。",l,H-45,w,30,captionFont);
}
