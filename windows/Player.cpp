#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <commdlg.h>
#include <wrl.h>
#include <string>
#include <algorithm>
#include "WebView2.h"

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
using std::wstring;
static HWND window;
static ComPtr<ICoreWebView2Controller> controller;
static ComPtr<ICoreWebView2> web;
static bool testing,fullscreen,lowMemory;
static void memoryPolicy(bool background){
    ComPtr<ICoreWebView2_19> modern;
    if(web&&SUCCEEDED(web.As(&modern)))modern->put_MemoryUsageTargetLevel(
        lowMemory||background ? COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW : COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_NORMAL);
}
static WINDOWPLACEMENT placement{sizeof(placement)};
static const wchar_t* home=L"https://storylite.invalid/index.html";
static wstring folder;
static void fail(){
    if(!testing) MessageBoxW(window,L"请检查 web 目录和 Microsoft Edge WebView2 Runtime。",L"StoryLite",MB_ICONERROR);
    PostQuitMessage(3);
}
static void fit(){
    if(!controller)return;
    RECT r;GetClientRect(window,&r);controller->put_Bounds(r);
}
static void toggle(bool enable){
    if(enable==fullscreen)return;
    fullscreen=enable;
    if(enable){
        GetWindowPlacement(window,&placement);
        MONITORINFO info{sizeof(info)};
        GetMonitorInfo(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&info);
        RECT r=info.rcMonitor;
        SetWindowLongPtr(window,GWL_STYLE,WS_POPUP|WS_VISIBLE);
        SetWindowPos(window,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
    }else{
        SetWindowLongPtr(window,GWL_STYLE,WS_OVERLAPPEDWINDOW|WS_VISIBLE);
        SetWindowPlacement(window,&placement);
        SetWindowPos(window,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOZORDER|SWP_NOMOVE|SWP_NOSIZE);
    }
}
static LRESULT CALLBACK events(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    switch(msg){
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={480,340};return 0;
    case WM_SIZE:
        if(controller)controller->put_IsVisible(w!=SIZE_MINIMIZED);
        memoryPolicy(w==SIZE_MINIMIZED);fit();return 0;
    case WM_SETFOCUS:if(controller)controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);return 0;
    case WM_CLOSE:DestroyWindow(hwnd);return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    case WM_TIMER:
        if(!testing)return 0;
        if(w==1){PostQuitMessage(4);return 0;}
        if(w==2&&web){
            KillTimer(hwnd,2);
            web->ExecuteScript(LR"JS((()=>{
                if(!window.LocalSpine||!$('memRows').childElementCount)return 0;
                const good=$('memory').open&&!$('memList').hidden&&typeof LocalSpine.load==='function'&&
                    typeof MemorialFolders.scan==='function'&&typeof window.MemorialIndex?.read==='function'&&
                    typeof BondStage.show==='function';
                $('memExit').click();
                return good?1:-1;
            })())JS",Callback<ICoreWebView2ExecuteScriptCompletedHandler>([](HRESULT hr,LPCWSTR value){
                if(FAILED(hr)||!value)PostQuitMessage(5);
                else if(wcscmp(value,L"0")==0)SetTimer(window,2,160,nullptr);
                else PostQuitMessage(wcscmp(value,L"1")==0?0:5);
                return S_OK;
            }).Get());
        }
        return 0;
    }
    return DefWindowProc(hwnd,msg,w,l);
}
static HRESULT configure(HRESULT status,ICoreWebView2Controller* ctrl){
    if(FAILED(status)||!ctrl){fail();return S_OK;}
    controller=ctrl;
    controller->get_CoreWebView2(&web);
    ComPtr<ICoreWebView2_3> local;
    if(!web||FAILED(web.As(&local))||FAILED(local->SetVirtualHostNameToFolderMapping(
        L"storylite.invalid",folder.c_str(),COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY))){
        fail();return S_OK;
    }
    ComPtr<ICoreWebView2Settings> cfg;
    web->get_Settings(&cfg);
    cfg->put_AreDefaultContextMenusEnabled(FALSE);
    cfg->put_AreDevToolsEnabled(FALSE);
    cfg->put_IsStatusBarEnabled(FALSE);
    cfg->put_AreHostObjectsAllowed(FALSE);
    cfg->put_IsWebMessageEnabled(FALSE);
    EventRegistrationToken token{};
    web->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
        [](ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* e){
            LPWSTR uri=nullptr;e->get_Uri(&uri);
            e->put_Cancel(!uri||wcscmp(uri,home)!=0);CoTaskMemFree(uri);return S_OK;
        }).Get(),&token);
    web->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
        [](ICoreWebView2*,ICoreWebView2NewWindowRequestedEventArgs* e){return e->put_Handled(TRUE);}
    ).Get(),&token);
    web->add_PermissionRequested(Callback<ICoreWebView2PermissionRequestedEventHandler>(
        [](ICoreWebView2*,ICoreWebView2PermissionRequestedEventArgs* e){return e->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);}
    ).Get(),&token);
    web->add_ContainsFullScreenElementChanged(Callback<ICoreWebView2ContainsFullScreenElementChangedEventHandler>(
        [](ICoreWebView2* sender,IUnknown*){BOOL yes=FALSE;sender->get_ContainsFullScreenElement(&yes);toggle(yes!=0);return S_OK;}
    ).Get(),&token);
    ComPtr<ICoreWebView2_4> download;
    if(SUCCEEDED(web.As(&download))){
        download->add_DownloadStarting(Callback<ICoreWebView2DownloadStartingEventHandler>(
            [](ICoreWebView2*,ICoreWebView2DownloadStartingEventArgs* e){
                ComPtr<ICoreWebView2DownloadOperation> task;e->get_DownloadOperation(&task);
                LPWSTR uri=nullptr,path=nullptr;
                task->get_Uri(&uri);e->get_ResultFilePath(&path);
                wstring name=path?path:L"";
                bool allowed=uri&&wstring(uri).find(L"blob:https://storylite.invalid/")==0 &&
                    name.size()>8&&_wcsicmp(name.c_str()+name.size()-8,L".slstory")==0;
                CoTaskMemFree(uri);CoTaskMemFree(path);
                if(!allowed)e->put_Cancel(TRUE);
                // WebView2's download UI handles filename conflicts without a nested modal loop.
                return S_OK;
            }).Get(),&token);
    }
    if(testing)web->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>(
        [](ICoreWebView2* page,ICoreWebView2NavigationCompletedEventArgs* e){
            BOOL success=FALSE;e->get_IsSuccess(&success);
            if(!success){PostQuitMessage(2);return S_OK;}
            return page->ExecuteScript(LR"JS((()=>{
                if(typeof addBooks!=='function'||!window.theatre||document.querySelectorAll('#tabs button').length!==5||
                   !$('tabs').contains($('openMemory'))||!$('importMemorial')||!$('memImport')||
                   typeof Compiled!=='object'||!document.getElementById('opt-clickFX'))return false;
                const ep={title:'test',start:'a',nodes:[
                    {id:'a',lines:[{text:'FIRST'}],options:[{text:'NEXT',to:'b'}]},
                    {id:'b',lines:[{text:'LAST'}]}
                ]};
                const episodes=[Compiled.unpack(ep.title,Compiled.plan(ep))];
                theatre.cfg.speed=0;
                theatre.cfg.choice=false;
                startEpisode({meta:{kind:'fan',title:'test',episodes},files:new Map()},0);
                if(view!=='stage'||$('words').textContent!=='FIRST')return false;
                next();
                const choice=$('options').querySelector('button');
                if(!choice)return false;
                choice.click();
                next();
                if($('words').textContent!=='LAST')return false;
                undo();undo();
                if(lines[pos][0]!=='q'||!$('options').querySelector('button'))return false;
                theatre.cfg.lobby=false;
                $('openMemory').click();
                MemoryViewer.loadRuntime();
                return $('memory').open;
            })())JS",
                Callback<ICoreWebView2ExecuteScriptCompletedHandler>([](HRESULT hr,LPCWSTR json){
                    if(SUCCEEDED(hr)&&json&&wcscmp(json,L"true")==0)SetTimer(window,2,160,nullptr);
                    else PostQuitMessage(1);
                    return S_OK;
                }).Get());
        }).Get(),&token);
    fit();
    MEMORYSTATUSEX ram{sizeof(ram)};
    if(GlobalMemoryStatusEx(&ram)&&ram.ullTotalPhys<=3ull*1024*1024*1024){
        lowMemory=true;
        memoryPolicy(false);
        web->AddScriptToExecuteOnDocumentCreated(L"window.storyLowMemory=true",nullptr);
    }
    if(FAILED(web->Navigate(home)))fail();
    return S_OK;
}
static HRESULT environment(HRESULT hr,ICoreWebView2Environment* env){
    if(FAILED(hr)||!env||FAILED(env->CreateCoreWebView2Controller(window,
        Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(configure).Get())))fail();
    return S_OK;
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE,LPWSTR args,int show){
    testing=wcscmp(args,L"--self-test")==0;
    SetProcessDPIAware();
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 2;
    wchar_t path[32768];
    GetModuleFileName(nullptr,path,32768);
    folder=path;folder.resize(folder.find_last_of(L'\\')+1);folder+=L"web";
    if(GetFileAttributes((folder+L"\\index.html").c_str())==INVALID_FILE_ATTRIBUTES){fail();return 3;}
    WNDCLASS wc{};wc.hInstance=app;wc.lpszClassName=L"StoryLitePlayer";wc.lpfnWndProc=events;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
    RegisterClass(&wc);
    RECT area;SystemParametersInfo(SPI_GETWORKAREA,0,&area,0);
    int width=std::min(1280L,(area.right-area.left)*9/10),height=std::min(760L,(area.bottom-area.top)*9/10);
    window=CreateWindow(wc.lpszClassName,L"StoryLite 4.0.0  ·  WebView2",WS_OVERLAPPEDWINDOW,
        (area.left+area.right-width)/2,(area.top+area.bottom-height)/2,width,height,nullptr,nullptr,app,nullptr);
    if(!window)return 3;
    if(testing)SetTimer(window,1,25000,nullptr);else ShowWindow(window,show);
    PWSTR data=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&data)))return 3;
    wstring profile=wstring(data)+L"\\StoryLite\\WebView2";CoTaskMemFree(data);
    if(FAILED(CreateCoreWebView2EnvironmentWithOptions(nullptr,profile.c_str(),nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(environment).Get())))fail();
    MSG msg{};
    while(GetMessage(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessage(&msg);}
    if(controller)controller->Close();
    web.Reset();controller.Reset();CoUninitialize();
    return static_cast<int>(msg.wParam);
}
