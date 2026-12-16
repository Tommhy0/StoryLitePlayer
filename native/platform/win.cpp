#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>
#include <GL/gl.h>
#include <filesystem>
#include <chrono>
#include <fstream>
#include <algorithm>
#include "draw.h"
#include "app.h"
#include "audio.h"
namespace sl {
using namespace std;
namespace fs=std::filesystem;
static HWND win;
static string home,out;
static bool quit=false,full=false,test=false,down=false,hidden=false;
static int width=1280,height=720;
static WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
static string utf(const wchar_t* p){return fs::path(p).u8string();}
string workDir(){return home;}
string configPath(){return (test?out:home)+"/library.json";}
void requestExit(){quit=true;}
void trace(const string& msg){
 OutputDebugStringA((msg+"\n").c_str());
 if(test){ofstream f(fs::u8path(out+"/report.txt"),ios::app);f<<msg<<"\n";}
}
void fullscreen(){
 if(full){
  SetWindowLongW(win,GWL_STYLE,WS_OVERLAPPEDWINDOW|WS_VISIBLE);
  SetWindowPlacement(win,&placement);
  SetWindowPos(win,nullptr,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOZORDER|SWP_FRAMECHANGED);
 }else{
  MONITORINFO mon{sizeof(mon)};GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mon);
  auto r=mon.rcMonitor;GetWindowPlacement(win,&placement);
  SetWindowLongW(win,GWL_STYLE,WS_POPUP|WS_VISIBLE);
  SetWindowPos(win,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
 }
 full=!full;
}
string exportDir(){return home+"/Compiled";}
bool hasPicker(){return true;}
static void browse(bool mem,bool files){
 IFileOpenDialog* dlg=nullptr;
 if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dlg))))return;
 DWORD flags;dlg->GetOptions(&flags);dlg->SetOptions(flags|(files?FOS_ALLOWMULTISELECT|FOS_FILEMUSTEXIST:FOS_PICKFOLDERS)|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_DONTADDTORECENT);
 if(files){
  const COMDLG_FILTERSPEC filters[]={{L"剧情与记忆大厅索引",L"*.slstory;*.aap;*.aap2;*.json"},{L"所有文件",L"*.*"}};
  dlg->SetFileTypes(2,filters);
 }
 dlg->SetTitle(files?L"导入剧情或索引文件":mem?L"选择记忆大厅目录":L"选择 Library 或需要追加的文件夹");
 if(SUCCEEDED(dlg->Show(win))){
  IShellItemArray* all=nullptr;Strings paths;
  if(SUCCEEDED(dlg->GetResults(&all))){
   DWORD n=0;all->GetCount(&n);
   for(DWORD i=0;i<n&&i<128;i++){
    IShellItem* item=nullptr;
    if(FAILED(all->GetItemAt(i,&item)))continue;
    PWSTR p=nullptr;
    if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&p))){paths.push_back(utf(p));CoTaskMemFree(p);}
    item->Release();
   }
   all->Release();
  }
  if(!paths.empty())directories(paths,mem);
 }
 dlg->Release();invalidate();
}
void chooseFolder(bool mem){browse(mem,false);}
void chooseFiles(){browse(false,true);}
static void appendWide(const wchar_t* value,int len){
 if(!value||len<=0)return;
 char out[260];int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value,min(len,64),out,sizeof(out),nullptr,nullptr);
 if(n>0)inputText(string(out,n));
}
static void pos(int action,LPARAM l){pointer(action,GET_X_LPARAM(l)*W/width,GET_Y_LPARAM(l)*H/height);}
static void syncMotion(){
 BOOL enabled=TRUE;
 if(SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0))reducedMotion(!enabled);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
  case WM_CLOSE:quit=true;return 0;
  case WM_ERASEBKGND:return 1;
  case WM_PAINT:ValidateRect(h,nullptr);invalidate();return 0;
  case WM_SIZE:width=max(1,(int)LOWORD(l));height=max(1,(int)HIWORD(l));hidden=w==SIZE_MINIMIZED;pause(hidden);invalidate();return 0;
  case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize={800,480};return 0;
  case WM_DROPFILES:{
   HDROP drop=(HDROP)w;UINT count=DragQueryFileW(drop,0xffffffff,nullptr,0);
   Strings paths;for(UINT i=0;i<count&&i<128;i++){wchar_t path[32768];DragQueryFileW(drop,i,path,32768);paths.push_back(utf(path));}
   directories(paths);
   DragFinish(drop);return 0;
  }
  // Win32 promotes the primary touch/pen contact into this same mouse stream.
  // Listening only once avoids a second burst from compatibility events.
  case WM_LBUTTONDOWN:if(!down){down=true;SetCapture(h);pos(0,l);}return 0;
  case WM_MOUSEMOVE:pos(down?1:4,l);return 0;
  case WM_LBUTTONUP:if(down){down=false;ReleaseCapture();pos(2,l);}return 0;
  case WM_CAPTURECHANGED:if(down){down=false;pointer(3,0,0);}return 0;
  case WM_KILLFOCUS:case WM_CANCELMODE:
   down=false;pointer(3,0,0);if(GetCapture()==h)ReleaseCapture();return 0;
  case WM_SETTINGCHANGE:case WM_SETFOCUS:syncMotion();break;
  case WM_RBUTTONUP:key(27);return 0;
  case WM_MOUSEWHEEL:wheel(-float(GET_WHEEL_DELTA_WPARAM(w))*0.96f);return 0;
  case WM_CHAR:{
   if(!typing()||w<32)return 0;
   static wchar_t high=0;wchar_t c=(wchar_t)w;
   if(c>=0xd800&&c<=0xdbff){high=c;return 0;}
   if(c>=0xdc00&&c<=0xdfff&&high){wchar_t cp[2]={high,c};appendWide(cp,2);}
   else appendWide(&c,1);
   high=0;return 0;
  }
  case WM_PASTE:
   if(typing()&&OpenClipboard(h)){
    if(auto data=GetClipboardData(CF_UNICODETEXT)){
     auto p=(const wchar_t*)GlobalLock(data);
     if(p){appendWide(p,int(wcsnlen_s(p,min<size_t>(64,GlobalSize(data)/sizeof(wchar_t)))));GlobalUnlock(data);}
    }
    CloseClipboard();
   }
   return 0;
  case WM_KEYDOWN:
   if(typing()&&w=='V'&&(GetKeyState(VK_CONTROL)&0x8000)){SendMessageW(h,WM_PASTE,0,0);return 0;}
   if(!(l&(1LL<<30)))key(w==VK_LEFT?256:w==VK_RIGHT?257:w==VK_F11?'F':int(w));return 0;
 }
 return DefWindowProcW(h,m,w,l);
}
int run(HINSTANCE inst){
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 SetProcessDPIAware();
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);home=fs::path(path).parent_path().u8string();
 int argc;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);Strings inputs;
 for(int i=1;i<argc;i++){
  wstring arg=args[i];
  if(arg==L"--check"&&i+1<argc){test=true;out=utf(args[++i]);fs::create_directories(fs::u8path(out));ofstream clear(fs::u8path(out+"/report.txt"));}
  else if(arg==L"--memorial"&&i+1<argc)inputs.push_back("mem:"+utf(args[++i]));
  else if(arg==L"--size"&&i+2<argc){width=clamp(_wtoi(args[++i]),800,4096);height=clamp(_wtoi(args[++i]),450,2160);}
  else inputs.push_back(utf(args[i]));
 }
 LocalFree(args);
 WNDCLASSW c{};c.lpfnWndProc=proc;c.hInstance=inst;c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.style=CS_OWNDC;c.lpszClassName=L"SLNative";
 RegisterClassW(&c);
 if(!test){width=min(width,int(GetSystemMetrics(SM_CXSCREEN)*.9));height=min(width*9/16,int(GetSystemMetrics(SM_CYSCREEN)*.85));}
 RECT r={0,0,width,height};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
 win=CreateWindowW(c.lpszClassName,L"蔚蓝剧场  ·  StoryLite 4.0.2  C++",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);
 HDC dc=GetDC(win);PIXELFORMATDESCRIPTOR p{};p.nSize=sizeof(p);p.nVersion=1;p.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;p.iPixelType=PFD_TYPE_RGBA;p.cColorBits=32;
 int pf=ChoosePixelFormat(dc,&p);if(!pf||!SetPixelFormat(dc,pf,&p))return 3;
 auto gl=wglCreateContext(dc);if(!gl||!wglMakeCurrent(dc,gl))return 4;
 using VSync=BOOL(WINAPI*)(int);
 auto vsync=(VSync)wglGetProcAddress("wglSwapIntervalEXT");if(vsync)vsync(test?0:1);
 initGL();syncMotion();init(inputs);if(test)audio::mute(true);
 if(!test){DragAcceptFiles(win,TRUE);ShowWindow(win,SW_SHOW);UpdateWindow(win);}
 using Clock=chrono::steady_clock;auto last=Clock::now(),t0=last;
 // Sleep against an absolute frame deadline. Mouse messages can wake this
 // timer, but a drag must never turn a 30 Hz scene into an uncapped loop.
 HANDLE alarm=CreateWaitableTimerExW(nullptr,nullptr,0x2,TIMER_MODIFY_STATE|SYNCHRONIZE);
 const bool coarse=!alarm&&timeBeginPeriod(1)==TIMERR_NOERROR;
 int wait=0,stage=0,rc=0;MSG msg;
 auto due=last;
 while(!quit){
  if(!test){
   if(wait<0&&!dirty)MsgWaitForMultipleObjectsEx(0,nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
   else if(wait>0){
    auto left=chrono::duration_cast<chrono::nanoseconds>(due-Clock::now()).count();
    if(left>0&&(!dirty||wait<=33)){
     LARGE_INTEGER deadline;deadline.QuadPart=-(left+99)/100;
     if(alarm&&SetWaitableTimer(alarm,&deadline,0,nullptr,nullptr,FALSE))
      MsgWaitForMultipleObjectsEx(1,&alarm,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
     else MsgWaitForMultipleObjectsEx(0,nullptr,DWORD((left+999999)/1000000),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
   }
  }
  while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT)quit=true;TranslateMessage(&msg);DispatchMessageW(&msg);}
  if(quit)break;
  if(hidden){dirty=false;wait=-1;continue;}
  auto now=Clock::now();
  if(!test&&wait>0&&now<due&&(!dirty||wait<=33))continue;
  if(!test&&wait<0&&!dirty)continue;
  auto scheduled=wait>0&&wait<=33?due:now;
  float dt=chrono::duration<float>(now-last).count();last=now;
  beginGL(width,height);wait=draw(min(dt,.1f));presentGL();
  if(test){
   if(automate(out,stage))break;
   if(chrono::duration<double>(now-t0).count()>110){trace("TIMEOUT "+to_string(stage));rc=5;break;}
  }
  SwapBuffers(dc);
  if(wait>0){
   auto span=chrono::microseconds(wait==16?16667:wait==33?33333:wait*1000);
   due=scheduled+span;
   if(due<=now||due>now+span)due=now+span;
  }
  if(test&&stage<10)Sleep(3);
 }
 if(alarm)CloseHandle(alarm);
 if(coarse)timeEndPeriod(1);
 stop();endGL();wglMakeCurrent(nullptr,nullptr);wglDeleteContext(gl);ReleaseDC(win,dc);DestroyWindow(win);CoUninitialize();return rc;
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int){
 try{return sl::run(inst);}catch(const std::exception& e){sl::trace(e.what());return 6;}
}
