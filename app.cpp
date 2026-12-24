#define UNICODE
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <fstream>
#include <algorithm>
#include <string>
#include "decimal.hpp"
#include "export.hpp"
#include <commctrl.h>
#pragma comment(lib,"comctl32.lib")
HWND grid;
sheet::Values samples;
unsigned columns=1;

HWND places;
using namespace std;
HWND win,lo,hi,num,status,preview,copyBtn,saveBtn,go;
HFONT normal,title,big;
HBRUSH bg=CreateSolidBrush(RGB(241,246,248));
wstring resultsText;
int dpi;
int px(int n){return MulDiv(n,dpi,96);}
HFONT font(int n,int weight){
 return CreateFontW(-px(n),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
}
HWND add(const wchar_t* cls,const wchar_t* text,int x,int y,int w,int h,DWORD style=0,int id=0,HFONT f=nullptr){
 HWND c=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,px(x),px(y),px(w),px(h),win,(HMENU)(INT_PTR)id,GetModuleHandle(nullptr),nullptr);
 SendMessage(c,WM_SETFONT,(WPARAM)(f?f:normal),TRUE);return c;
}
bool decimalMode=false,collapsed=false,ready=false,ok=false;
HWND menuBtn,integerBtn,decimalBtn;
wstring params[2][4]={{L"1",L"100",L"10",L"0"},{L"0",L"1",L"10",L"20"}};
rng::U number(HWND c){
 wchar_t b[161];GetWindowText(c,b,161);wstring s=b;
 if(s.empty()||s.find_first_not_of(L"0123456789")!=wstring::npos)throw invalid_argument("integer");
 return stoull(s);
}
bool stale=false;
void parametersChanged(){
 stale=!samples.empty();
 SetWindowText(status,stale?L"参数已更改，仍显示上次结果。生成成功后将替换。":L"每批最多 100000 个，整数部分最多 32 位。");
 InvalidateRect(win,nullptr,FALSE);
}
std::wstring field(HWND c){wchar_t b[161];GetWindowText(c,b,161);return b;}
void arrange(const sheet::Values& values){
 wstring formatted;
 wstring shown;
 size_t longest=0;
 for(size_t i=0;i<values.size();i++){
  formatted+=values[i];
  formatted+=(i%columns==columns-1||i+1==values.size())?L"\r\n":L"\t";
  if(i<100){shown=formatted;longest=max(longest,values[i].size());}
 }
 if(columns==1)SetWindowText(preview,shown.c_str());
 else{
  SendMessage(grid,WM_SETREDRAW,FALSE,0);
  ListView_DeleteAllItems(grid);
  while(ListView_DeleteColumn(grid,0)){}
  for(unsigned c=0;c<columns;c++){
   LVCOLUMN col={};col.mask=LVCF_WIDTH|LVCF_TEXT|LVCF_SUBITEM;
   col.iSubItem=c;col.cx=px(max(92,int(longest)*11+26));
   auto name=to_wstring(c+1);col.pszText=name.data();
   ListView_InsertColumn(grid,c,&col);
  }
  for(unsigned i=0;i<values.size()&&i<100;i++){
   LVITEM item={};item.mask=LVIF_TEXT;item.iItem=i/columns;item.pszText=const_cast<wchar_t*>(values[i].c_str());
   if(i%columns==0)ListView_InsertItem(grid,&item);
   else ListView_SetItemText(grid,i/columns,i%columns,item.pszText);
  }
  SendMessage(grid,WM_SETREDRAW,TRUE,0);ShowWindow(grid,SW_HIDE);
 }
 resultsText.swap(formatted);
}
void draw(){
 try{
 auto n=number(num),p=number(places);
 if(!n||n>100000||p>100||(decimalMode&&!p))throw invalid_argument("limits");
 if(!decimalMode&&(field(lo).find(L".")!=wstring::npos||field(hi).find(L".")!=wstring::npos))throw invalid_argument("integer");
 rng::Decimal range(field(lo),field(hi),(unsigned)p);
 sheet::Values batch;
 batch.reserve(size_t(n));
 for(unsigned i=0;i<n;++i)batch.push_back(range.sample(rng::readSeed));
 arrange(batch);
 samples.swap(batch);
 stale=false;
 InvalidateRect(win,nullptr,FALSE);
 ShowWindow(columns==1?preview:grid,SW_SHOWNA);
 EnableWindow(copyBtn,TRUE);EnableWindow(saveBtn,TRUE);
 SetWindowText(status,(L"已生成 "+to_wstring(n)+L" 个数"+(n>100?L"   ·   仅预览前 100 个，复制和导出包含全部":L"")).c_str());
 }catch(const logic_error&){SetWindowText(status,decimalMode?L"请检查上下限、数量和小数位数，范围精度不能超过所选位数。":L"请填写不超过 32 位的整数，最小值不能大于最大值，数量为 1 至 100000。");}
 catch(...){SetWindowText(status,L"取数失败，未生成新结果。请稍后重试。");}
}
bool copyAll(){
 if(!OpenClipboard(win))return false;
 size_t len=(resultsText.size()+1)*sizeof(wchar_t);
 auto mem=GlobalAlloc(GMEM_MOVEABLE,len);
 void* p=mem?GlobalLock(mem):nullptr;
 if(p){memcpy(p,resultsText.c_str(),len);GlobalUnlock(mem);}
 bool ok=p&&EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,mem);
 if(!ok&&mem)GlobalFree(mem);
 CloseClipboard();return ok;
}
void save(){
 wchar_t path[MAX_PATH]=L"SeedDesk";OPENFILENAMEW dlg={};
 dlg.lStructSize=sizeof dlg;dlg.hwndOwner=win;dlg.lpstrFile=path;dlg.nMaxFile=MAX_PATH;
 dlg.lpstrFilter=L"Excel 工作簿 (*.xlsx)\0*.xlsx\0CSV 文件 (*.csv)\0*.csv\0文本文件 (*.txt)\0*.txt\0";
 dlg.lpstrDefExt=L"";dlg.nFilterIndex=1;
 dlg.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
 if(!GetSaveFileName(&dlg))return;
 wstring file=path;
 if(!dlg.nFileExtension){
  file+=dlg.nFilterIndex==1?L".xlsx":dlg.nFilterIndex==2?L".csv":L".txt";
  if(GetFileAttributes(file.c_str())!=INVALID_FILE_ATTRIBUTES&&MessageBox(win,file.c_str(),L"覆盖已有文件？",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
 }
 auto ext=wcsrchr(file.c_str(),L'.');
 bool x=ext&&!_wcsicmp(ext,L".xlsx"),c=ext&&!_wcsicmp(ext,L".csv");
 if(!x&&!c&&(!ext||_wcsicmp(ext,L".txt"))){SetWindowText(status,L"请使用 .xlsx、.csv 或 .txt 扩展名。");return;}
 try{
  ofstream out;out.exceptions(ios::failbit|ios::badbit);out.open(file.c_str(),ios::binary);
  sheet::write(out,samples,columns,x,c);out.close();
  SetWindowText(status,c?L"CSV 已导出。用 Excel 打开长数字时，请按文本列导入。":L"已导出全部结果。");
 }catch(...){SetWindowText(status,L"保存失败，请检查文件是否被占用及目录权限。");}
}
constexpr COLORREF ink=RGB(14,64,75),paper=RGB(241,246,248);
HFONT captionFont,mono;
int W=860,H=570;
int side(){return collapsed?64:184;}
int leftEdge(){return side()+26;}
int col(){return (W-leftEdge()-26-36-14*(decimalMode?3:2))/(decimalMode?4:3);}
HWND boxes[4];
void box(HDC d,int x,int y,int w,int h,COLORREF fill,COLORREF border,int rad=9){
 auto p=CreatePen(PS_SOLID,1,border);auto br=CreateSolidBrush(fill);
 auto op=SelectObject(d,p),ob=SelectObject(d,br);
 RoundRect(d,px(x),px(y),px(x+w),px(y+h),px(rad),px(rad));
 SelectObject(d,op);SelectObject(d,ob);DeleteObject(p);DeleteObject(br);
}
void label(HDC d,wstring s,int x,int y,int width,int height,HFONT f,UINT align=DT_LEFT,COLORREF color=ink){
 RECT r={px(x),px(y),px(x+width),px(y+height)};
 auto old=SelectObject(d,f);SetBkMode(d,TRANSPARENT);SetTextColor(d,color);
 DrawText(d,s.c_str(),-1,&r,align|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);SelectObject(d,old);
}
void moveCtl(HWND c,int x,int y,int width,int height){
 MoveWindow(c,px(x),px(y),px(width),px(height),FALSE);
}
#include "bench.hpp"
bool settings=false,enterKey=true;
HWND prefs,opts[4];
void addChoice(int index,int value,const wstring& text,int current){
 HWND c=opts[index];
 auto row=SendMessage(c,CB_ADDSTRING,0,(LPARAM)text.c_str());
 SendMessage(c,CB_SETITEMDATA,row,value);
 if(value==current)SendMessage(c,CB_SETCURSEL,row,0);
}
void createOptions(){
 for(int j=0;j<4;++j){
  opts[j]=add(L"COMBOBOX",L"",0,0,140,156,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,6+j);
  SendMessage(opts[j],CB_SETITEMHEIGHT,WPARAM(-1),px(28));
  SendMessage(opts[j],CB_SETITEMHEIGHT,0,px(25));
 }
 addChoice(0,1,L"开启",enterKey);
 addChoice(0,0,L"关闭",enterKey);
 for(int v:{1,3,5,10})addChoice(1,v,to_wstring(v)+L" 秒",durationSec);
 for(int v=1;v<=8;v++)if(v==2||v==4||v==8||v==workers)
  addChoice(2,v,to_wstring(v)+L" 线程",workers);
 for(unsigned v:{1,2,3,4,5,8,10})
  addChoice(3,v,v==1?L"每行一个":L"表格 · "+to_wstring(v)+L" 列",columns);
}

void layout(){
 moveCtl(prefs,8,H-59,side()-16,44);
 for(int i=0;i<4;i++){
  moveCtl(opts[i],W-190,88+84*i,140,156);
  ShowWindow(opts[i],settings?SW_SHOWNA:SW_HIDE);
 }
 moveCtl(perf,8,H-109,side()-16,44);
 moveCtl(runBtn,W-180,196,136,38);
 ShowWindow(runBtn,bench?SW_SHOWNA:SW_HIDE);
 for(HWND c:{lo,hi,num,go,copyBtn,saveBtn,status})ShowWindow(c,bench||settings?SW_HIDE:SW_SHOWNA);
 ShowWindow(grid,columns>1&&!bench&&!settings&&!resultsText.empty()?SW_SHOWNA:SW_HIDE);
 ShowWindow(preview,columns==1&&!bench&&!settings&&!resultsText.empty()?SW_SHOWNA:SW_HIDE);
 int l=leftEdge(),r=W-26,w=r-l;
 moveCtl(menuBtn,8,14,48,42);
 moveCtl(integerBtn,8,74,side()-16,44);moveCtl(decimalBtn,8,124,side()-16,44);
 for(int i=0;i<4;++i)moveCtl(boxes[i],l+28+i*(col()+14),125,col()-20,24);
 ShowWindow(places,!bench&&!settings&&decimalMode?SW_SHOWNA:SW_HIDE);
 moveCtl(go,r-164,172,146,38);
 moveCtl(copyBtn,r-230,252,100,34);moveCtl(saveBtn,r-120,252,102,34);
 moveCtl(grid,l+19,307,w-38,H-384);
 moveCtl(preview,l+19,307,w-38,H-384);
 moveCtl(status,l,H-46,w,26);
 RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_ERASE);
}
void paint(HDC d){
 RECT rc;GetClientRect(win,&rc);FillRect(d,&rc,bg);
 int l=leftEdge(),w=W-26-l;
 COLORREF edge=GetSysColor(COLOR_3DLIGHT),white=GetSysColor(COLOR_WINDOW);
 box(d,side(),0,1,H,edge,edge,0);
 if(!collapsed)label(d,L"SeedDesk",61,14,120,42,big);
 if(settings){
  label(d,L"设置",l,13,240,46,title);
  const wchar_t* names[]={L"回车生成",L"性能测试时长",L"多线程测试",L"结果显示方式"};
  const wchar_t* hints[]={L"在数字输入框中按 Enter 生成结果",L"每组运行 1、3、5 或 10 秒",L"选择 2、4 或 8 个线程，普通生成仍为单线程",L"每行一个或表格排列，复制与导出同步调整"};
  for(int i=0;i<4;i++){
   int y=66+84*i;box(d,l,y,w,78,white,edge,16);
   label(d,names[i],l+18,y+10,w-180,26,big);
   label(d,hints[i],l+18,y+39,w-180,26,captionFont);
  }
  label(d,L"展开下拉列表后可滚动选择。设置仅在本次运行中生效。",l,408,w,32,captionFont);
  return;
 }
 if(bench){dashboard(d,l,w);return;}
 label(d,decimalMode?L"小数随机数":L"整数随机数",l,13,300,46,title);
 label(d,ok?L"●   RDSEED 可用":L"RDSEED 不可用",l+w-176,17,176,40,captionFont,DT_RIGHT);
 box(d,l,73,w,155,white,edge,18);
 const wchar_t* names[]={L"最小值",L"最大值",L"数量",L"小数位数"};
 for(int i=0;i<(decimalMode?4:3);++i){
  int x=l+18+i*(col()+14);
  label(d,names[i],x,85,col(),26,normal);
  box(d,x,116,col(),40,white,GetFocus()==boxes[i]?ink:GetSysColor(COLOR_3DSHADOW),10);
 }
 label(d,decimalMode?L"含上下限，允许重复   ·   小数位数 1–100":L"含上下限，允许重复   ·   支持负整数",l+18,172,w-190,38,captionFont);
 box(d,l,238,w,H-300,white,edge,18);
 label(d,stale?L"上次生成结果":L"生成结果",l+18,249,180,40,big);
 box(d,l+1,297,w-2,1,edge,edge,0);
 if(resultsText.empty()){
  label(d,ok?L"按 Enter 或点击「生成随机数」":L"此设备未提供 RDSEED 指令",l+12,300,w-24,H-366,normal,DT_CENTER);
 }
}
void buttonPaint(DRAWITEMSTRUCT* a){
 auto d=a->hDC;int id=a->CtlID;int width=MulDiv(a->rcItem.right,96,dpi),height=MulDiv(a->rcItem.bottom,96,dpi);
 bool nav=id>=10,sel=id==(settings?14:bench?13:decimalMode?12:11),pressed=a->itemState&ODS_SELECTED;
 bool enabled=!(a->itemState&ODS_DISABLED);
 FillRect(d,&a->rcItem,nav?bg:GetSysColorBrush(COLOR_WINDOW));
 if(!nav||sel||pressed)box(d,0,0,width,height,pressed?GetSysColor(COLOR_3DLIGHT):nav?RGB(255,255,255):GetSysColor(COLOR_BTNFACE),id==1&&enabled?ink:GetSysColor(COLOR_3DLIGHT),12);
 if(sel)box(d,1,12,3,20,ink,ink,3);
 if(id==10){
  auto pen=CreatePen(PS_SOLID,px(2),ink);auto old=SelectObject(d,pen);
  for(int i:{15,21,27}){MoveToEx(d,px(15),px(i),nullptr);LineTo(d,px(33),px(i));}
  SelectObject(d,old);DeleteObject(pen);
 }else if(nav){
  label(d,id==14?L"⚙":id==13?L"▥":id==11?L"#":L".0",4,0,40,height,big,DT_CENTER);
  if(!collapsed)label(d,id==14?L"设置":id==13?L"性能测试":id==11?L"整数":L"小数",51,0,width-60,height,normal);
 }else label(d,field(a->hwndItem),0,0,width,height,normal,DT_CENTER,enabled?ink:GetSysColor(COLOR_GRAYTEXT));
 if(a->itemState&ODS_FOCUS){RECT r=a->rcItem;InflateRect(&r,-4,-4);DrawFocusRect(d,&r);}
}
void switchMode(bool next){
 if(next==decimalMode&&ready)return;
 if(ready)for(int i=0;i<4;i++)params[decimalMode][i]=field(boxes[i]);
 ready=false;decimalMode=next;
 for(int i=0;i<4;i++)SetWindowText(boxes[i],params[decimalMode][i].c_str());
 parametersChanged();
 ready=true;layout();
}
LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
 switch(msg){
 case WM_GETMINMAXINFO:{
  auto info=(MINMAXINFO*)b;info->ptMinTrackSize={px(780),px(526)};return 0;}
 case WM_SIZE:if(ready&&a!=SIZE_MINIMIZED){W=MulDiv(LOWORD(b),96,dpi);H=MulDiv(HIWORD(b),96,dpi);layout();}return 0;
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;auto d=BeginPaint(w,&ps);if(ready)paint(d);EndPaint(w,&ps);return 0;}
 case WM_DRAWITEM:buttonPaint((DRAWITEMSTRUCT*)b);return TRUE;
 case WM_CTLCOLOREDIT:case WM_CTLCOLORSTATIC:{
  auto d=(HDC)a;bool st=(HWND)b==status;SetBkColor(d,st?paper:GetSysColor(COLOR_WINDOW));SetTextColor(d,ink);
  return (LRESULT)(st?bg:GetSysColorBrush(COLOR_WINDOW));}
 case WM_TIMER:if(a==42&&running)tick();return 0;
 case WM_COMMAND:
 if(!ready)return 0;
 if(HIWORD(a)==EN_SETFOCUS||HIWORD(a)==EN_KILLFOCUS)InvalidateRect(w,nullptr,FALSE);
 if(HIWORD(a)==EN_CHANGE&&(HWND)b!=preview)parametersChanged();
 switch(LOWORD(a)){
 case 1:if(!bench&&!settings&&ok)draw();break;
 case 4:if(!resultsText.empty())SetWindowText(status,copyAll()?L"已复制全部结果。":L"剪贴板忙，请重试。");break;
 case 3:if(!resultsText.empty())save();break;
 case 10:collapsed=!collapsed;SetWindowText(menuBtn,collapsed?L"展开导航":L"收起导航");layout();break;
 case 14:
 if(running){stopRun();stages[phase]={};note=L"离开页面后测试已停止。";}
 settings=true;bench=false;layout();break;
 case 6:case 7:case 8:case 9:{
  if(!settings||HIWORD(a)!=CBN_SELCHANGE)break;
  HWND c=(HWND)b;
  auto row=SendMessage(c,CB_GETCURSEL,0,0);
  if(row==CB_ERR)break;
  int value=int(SendMessage(c,CB_GETITEMDATA,row,0));
  if(value==CB_ERR)break;
  if(c==opts[0])enterKey=value!=0;
  else if(c==opts[3]){
   columns=value;
   if(!samples.empty())arrange(samples);
  }else{
   if(c==opts[1])durationSec=value;
   else workers=value;
   stages[0]={};stages[1]={};
   note=L"每组 "+to_wstring(durationSec)+L" 秒，统计 32 位 RDSEED 的实际读取表现。";
  }
  break;
 }
 case 13:settings=false;bench=true;layout();break;
 case 5:if(ok&&bench){
  if(running){stopRun();stages[phase]={};note=L"已停止，未完成的测试组已丢弃。";}
  else{phase=0;stages[0]={};stages[1]={};beginPhase();}
  InvalidateRect(win,nullptr,FALSE);
 }break;
 case 11:case 12:
 if(running){stopRun();stages[phase]={};note=L"离开页面后测试已停止。";}
 settings=false;bench=false;switchMode(LOWORD(a)==12);layout();break;
 }
 return 0;
 case WM_DESTROY:if(running)stopRun();PostQuitMessage(0);return 0;
 }
 return DefWindowProc(w,msg,a,b);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR args,int show){
 SetProcessDPIAware();HDC dc=GetDC(nullptr);dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(nullptr,dc);
 RECT area;SystemParametersInfo(SPI_GETWORKAREA,0,&area,0);
 dpi=min({dpi,MulDiv(area.right-area.left,96,900),MulDiv(area.bottom-area.top,96,640)});
 normal=font(15,400);title=font(25,650);big=font(18,600);captionFont=font(14,400);
 mono=CreateFontW(-px(18),0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Consolas");
 WNDCLASS wc={};wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=L"SeedDesk";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 wc.hIcon=(HICON)LoadImage(inst,MAKEINTRESOURCE(101),IMAGE_ICON,GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),LR_DEFAULTCOLOR); RegisterClass(&wc);DWORD style=WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN;
 RECT r={0,0,px(W),px(H)};AdjustWindowRect(&r,style,FALSE);
 win=CreateWindow(wc.lpszClassName,L"SeedDesk  ·  硬件随机数",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);
 if(!win)return 2;
 auto smallIcon=(HICON)LoadImage(inst,MAKEINTRESOURCE(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR);
 SendMessage(win,WM_SETICON,ICON_SMALL,(LPARAM)smallIcon);
 SendMessage(win,WM_SETICON,ICON_BIG,(LPARAM)wc.hIcon);
 ok=rng::available();
 auto button=[](int id,const wchar_t* s){return add(L"BUTTON",s,0,0,10,10,BS_OWNERDRAW|WS_TABSTOP,id);};
 menuBtn=button(10,L"收起导航");integerBtn=button(11,L"整数");decimalBtn=button(12,L"小数");
 for(int i=0;i<4;i++){
  boxes[i]=add(L"EDIT",L"",0,0,10,10,ES_AUTOHSCROLL|WS_TABSTOP|(i>=2?ES_NUMBER:0),20+i);
  SendMessage(boxes[i],EM_SETLIMITTEXT,160,0);
 }
 lo=boxes[0];hi=boxes[1];num=boxes[2];places=boxes[3];
 go=button(1,L"生成随机数");copyBtn=button(4,L"复制全部");saveBtn=button(3,L"导出…");
 INITCOMMONCONTROLSEX common={sizeof(common),ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&common);
 grid=add(WC_LISTVIEW,L"",0,0,10,10,LVS_REPORT|LVS_SINGLESEL|WS_TABSTOP,32,mono);
 ListView_SetExtendedListViewStyle(grid,LVS_EX_GRIDLINES|LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
 preview=add(L"EDIT",L"",0,0,10,10,ES_READONLY|ES_MULTILINE|ES_AUTOHSCROLL|WS_HSCROLL|WS_VSCROLL|WS_TABSTOP,30,mono);
 status=add(L"STATIC",L"",0,0,10,10,SS_LEFTNOWORDWRAP,31,captionFont);
 prefs=button(14,L"设置");createOptions();
 perf=button(13,L"性能测试");runBtn=button(5,L"开始测试");EnableWindow(runBtn,ok);
 EnableWindow(copyBtn,FALSE);EnableWindow(saveBtn,FALSE);EnableWindow(go,ok);switchMode(false);
 if(!wcscmp(args,L"--test")){
  if(!ok)return 3;
  if(!SendMessage(win,WM_GETICON,ICON_SMALL,0)||!SendMessage(win,WM_GETICON,ICON_BIG,0))return 10;
  auto click=[](HWND c){SendMessage(c,BM_CLICK,0,0);};
  auto selectOption=[](int j,int value){
   HWND c=opts[j];
   for(int k=0;k<SendMessage(c,CB_GETCOUNT,0,0);++k){
    if(SendMessage(c,CB_GETITEMDATA,k,0)!=value)continue;
    SendMessage(c,CB_SETCURSEL,k,0);
    SendMessage(win,WM_COMMAND,MAKEWPARAM(6+j,CBN_SELCHANGE),(LPARAM)c);
    return;
   }
  };
  if(SendMessage(opts[3],CB_GETCOUNT,0,0)!=7)return 21;
  SetWindowText(num,L"7");click(go);if(resultsText.empty()||resultsText.find('.')!=wstring::npos)return 4;
  auto prior=resultsText;
  SetWindowText(lo,L"-5");SetWindowText(hi,L"70");SetWindowText(num,L"7");
  if(resultsText!=prior||!stale||!IsWindowEnabled(copyBtn)||!IsWindowEnabled(saveBtn))return 22;
  click(menuBtn);click(decimalBtn);if(!collapsed||!decimalMode||resultsText!=prior)return 5;
  SetWindowText(places,L"100");click(go);if(resultsText.size()!=1040)return 6;
  auto original=samples;
  click(prefs);
  SendMessage(opts[3],CB_SETTOPINDEX,6,0);
  if(SendMessage(opts[3],CB_GETTOPINDEX,0,0)<=0)return 24;
  SendMessage(opts[3],CB_SETTOPINDEX,0,0);
  SendMessage(opts[3],WM_KEYDOWN,VK_DOWN,0);
  if(columns!=2||samples!=original)return 25;
  selectOption(3,3);click(decimalBtn);
  if(columns!=3||samples!=original||ListView_GetItemCount(grid)!=4)return 19;
  click(prefs);selectOption(3,1);click(decimalBtn);
  if(columns!=1||samples!=original||resultsText.size()!=1040)return 20;
  click(integerBtn);if(field(num)!=L"7"||field(places)!=L"0")return 7;
  click(menuBtn);click(decimalBtn);if(collapsed||field(places)!=L"100")return 8;
  SetWindowText(places,L"0");click(go);if(samples!=original||!IsWindowEnabled(saveBtn))return 9;
  SetWindowText(places,L"2");SetWindowText(num,L"1");click(go);
  if(stale||samples.size()!=1||resultsText.size()!=6)return 23;
  click(prefs);if(!settings||bench)return 16;
  selectOption(0,0);selectOption(1,5);selectOption(2,2);
  if(enterKey||durationSec!=5||workers!=2)return 17;
  selectOption(1,1);if(durationSec!=1)return 18;
  click(perf);if(!bench)return 11;
  click(menuBtn);click(runBtn);if(!running)return 12;
  click(runBtn);if(running)return 13;
  click(runBtn);
  while(running){Sleep(30);tick();}
  ofstream report("measure.txt");
  for(auto &s:stages){
   report<<s.hits<<" "<<s.miss<<" "<<s.seconds<<" "<<s.ones<<endl;
   uint64_t n=0;for(auto v:s.bins)n+=v;
   if(n!=s.hits||s.seconds<durationSec||!n||s.ones>32*n)return 14;
  }
  click(integerBtn);if(bench||field(num)!=L"7")return 15;
  return 0;
 }
 ShowWindow(win,show);SetFocus(go);MSG m;
 while(GetMessage(&m,nullptr,0,0)>0){
  if(settings&&m.message==WM_KEYDOWN&&(m.wParam==VK_RETURN||m.wParam==VK_ESCAPE)
     &&GetDlgCtrlID(m.hwnd)>=6&&GetDlgCtrlID(m.hwnd)<=9){
   TranslateMessage(&m);DispatchMessage(&m);continue;
  }
  if(m.message==WM_KEYDOWN&&m.wParam==VK_RETURN){
   if(m.hwnd==prefs||m.hwnd==perf||m.hwnd==menuBtn||m.hwnd==integerBtn||m.hwnd==decimalBtn||m.hwnd==copyBtn||m.hwnd==saveBtn)SendMessage(m.hwnd,BM_CLICK,0,0);
   else if(bench)SendMessage(runBtn,BM_CLICK,0,0);else if(!settings&&ok&&(enterKey||m.hwnd==go))draw();continue;
  }
  if(!IsDialogMessage(win,&m)){TranslateMessage(&m);DispatchMessage(&m);}
 }
 return 0;
}


