#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <string>
#include <vector>
#include <random>
#include <algorithm>

static HINSTANCE g_inst;
static HWND g_hwnd;
static bool g_snow = true, g_crosshair = true, g_overlayOn = false;
static int g_profile = 0, g_size = 22, g_tab = 0;
static COLORREF g_accent = RGB(164, 105, 255);
static std::mt19937 g_rng{ std::random_device{}() };
struct Flake { float x, y, v, r; };
static std::vector<Flake> flakes;

enum { ID_TAB_HOME=100, ID_TAB_STRETCH, ID_TAB_AIM, ID_TAB_EFFECTS, ID_TAB_SETTINGS,
       ID_TOGGLE_AIM=120, ID_TOGGLE_SNOW, ID_TOGGLE_OVERLAY, ID_PROFILE43, ID_PROFILE1610,
       ID_COLOR, ID_SIZE_MINUS, ID_SIZE_PLUS, ID_RESET, ID_APPLY };

static void Save() {
    wchar_t path[MAX_PATH]{}; GetModuleFileNameW(nullptr,path,MAX_PATH);
    std::wstring p(path); auto n=p.find_last_of(L"\\/");
    p=(n==std::wstring::npos?L"":p.substr(0,n+1))+L"settings.ini";
    WritePrivateProfileStringW(L"Visual",L"Crosshair",g_crosshair?L"1":L"0",p.c_str());
    WritePrivateProfileStringW(L"Visual",L"Snow",g_snow?L"1":L"0",p.c_str());
    WritePrivateProfileStringW(L"Visual",L"Profile",g_profile?L"16:10":L"4:3",p.c_str());
}
static void Load() {
    wchar_t path[MAX_PATH]{}; GetModuleFileNameW(nullptr,path,MAX_PATH);
    std::wstring p(path); auto n=p.find_last_of(L"\\/");
    p=(n==std::wstring::npos?L"":p.substr(0,n+1))+L"settings.ini";
    g_crosshair=GetPrivateProfileIntW(L"Visual",L"Crosshair",1,p.c_str())!=0;
    g_snow=GetPrivateProfileIntW(L"Visual",L"Snow",1,p.c_str())!=0;
    wchar_t b[32]{}; GetPrivateProfileStringW(L"Visual",L"Profile",L"4:3",b,32,p.c_str());
    g_profile=std::wstring(b)==L"16:10";
}
static void Text(HDC dc,const wchar_t* s,int x,int y,int size,COLORREF c,bool bold=false) {
    HFONT f=CreateFontW(-size,0,0,0,bold?FW_BOLD:FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    auto old=SelectObject(dc,f); SetBkMode(dc,TRANSPARENT); SetTextColor(dc,c);
    TextOutW(dc,x,y,s,(int)wcslen(s)); SelectObject(dc,old); DeleteObject(f);
}
static void Round(HDC dc,RECT r,COLORREF c,int radius=14) {
    HBRUSH b=CreateSolidBrush(c); HPEN p=CreatePen(PS_SOLID,1,c);
    auto ob=SelectObject(dc,b); auto op=SelectObject(dc,p);
    RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
    SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(b); DeleteObject(p);
}
static void Line(HDC dc,int x1,int y1,int x2,int y2,COLORREF c,int width=1) {
    HPEN p=CreatePen(PS_SOLID,width,c); auto old=SelectObject(dc,p);
    MoveToEx(dc,x1,y1,nullptr); LineTo(dc,x2,y2);
    SelectObject(dc,old); DeleteObject(p);
}
static void Button(HWND h,const wchar_t* label,int id,int x,int y,int w,int ht) {
    CreateWindowW(L"BUTTON",label,WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,x,y,w,ht,h,(HMENU)(INT_PTR)id,g_inst,nullptr);
}
static void Label(HWND h,const wchar_t* label,int x,int y,int w,int ht) {
    CreateWindowW(L"STATIC",label,WS_CHILD|WS_VISIBLE,x,y,w,ht,h,nullptr,g_inst,nullptr);
}
static void BuildControls(HWND h) {
    // All controls are recreated when switching tabs.
    for(int id=ID_TOGGLE_AIM;id<=ID_APPLY;++id) {
        HWND c=GetDlgItem(h,id); if(c) DestroyWindow(c);
    }
    const int ox=238;
    if(g_tab==0) {
        Button(h,g_crosshair?L"Прицел AWM  •  ВКЛ":L"Прицел AWM  •  ВЫКЛ",ID_TOGGLE_AIM,ox+20,190,230,42);
        Button(h,g_snow?L"Снежинки  •  ВКЛ":L"Снежинки  •  ВЫКЛ",ID_TOGGLE_SNOW,ox+270,190,230,42);
        Button(h,g_overlayOn?L"Скрыть оверлей":L"Показать оверлей",ID_TOGGLE_OVERLAY,ox+20,250,480,42);
        Button(h,L"Перейти к растяжению",ID_TAB_STRETCH,ox+20,330,230,42);
        Button(h,L"Настроить прицел",ID_TAB_AIM,ox+270,330,230,42);
    } else if(g_tab==1) {
        Button(h,g_profile==0?L"4:3  •  ВЫБРАНО":L"4:3",ID_PROFILE43,ox+20,190,220,58);
        Button(h,g_profile==1?L"16:10  •  ВЫБРАНО":L"16:10",ID_PROFILE1610,ox+260,190,220,58);
        Button(h,L"Сохранить профиль",ID_APPLY,ox+20,280,460,42);
    } else if(g_tab==2) {
        Button(h,g_crosshair?L"Прицел включён":L"Прицел выключен",ID_TOGGLE_AIM,ox+20,185,220,42);
        Button(h,L"Цвет: сменить",ID_COLOR,ox+260,185,220,42);
        Button(h,L"Размер  −",ID_SIZE_MINUS,ox+20,245,140,42);
        Button(h,L"Размер  +",ID_SIZE_PLUS,ox+175,245,140,42);
        Button(h,L"Показать / скрыть оверлей",ID_TOGGLE_OVERLAY,ox+20,315,460,42);
    } else if(g_tab==3) {
        Button(h,g_snow?L"Снежинки  •  ВКЛ":L"Снежинки  •  ВЫКЛ",ID_TOGGLE_SNOW,ox+20,190,220,42);
        Button(h,g_overlayOn?L"Скрыть оверлей":L"Показать оверлей",ID_TOGGLE_OVERLAY,ox+260,190,220,42);
    } else {
        Button(h,L"Сбросить настройки",ID_RESET,ox+20,190,460,42);
    }
}
static void Paint(HDC dc,RECT r) {
    HBRUSH bg=CreateSolidBrush(RGB(14,15,23)); FillRect(dc,&r,bg); DeleteObject(bg);
    RECT side{0,0,210,r.bottom}; HBRUSH sb=CreateSolidBrush(RGB(20,21,32)); FillRect(dc,&side,sb); DeleteObject(sb);
    Text(dc,L"STANDOFF",24,24,23,RGB(244,242,255),true);
    Text(dc,L"VISUAL TOOL",25,52,12,g_accent,true);
    Line(dc,20,83,190,83,RGB(54,48,70));
    const wchar_t* names[]={L"  Главная",L"  Растяжение",L"  Прицел AWM",L"  Эффекты",L"  Настройки"};
    for(int i=0;i<5;i++){
        RECT b{12,105+i*52,198,149+i*52};
        if(g_tab==i) Round(dc,b,RGB(55,39,79),10);
        Text(dc,names[i],25,118+i*52,15,g_tab==i?RGB(225,204,255):RGB(170,170,190),g_tab==i);
    }
    Text(dc,L"BLUESTACKS 5  /  WINDOWS",22,r.bottom-44,10,RGB(110,110,130),true);
    Text(dc,L"VISUAL CONTROL CENTER",238,28,12,g_accent,true);
    const wchar_t* titles[]={L"Обзор",L"Растяжение экрана",L"Прицел AWM",L"Визуальные эффекты",L"Настройки"};
    Text(dc,titles[g_tab],238,52,25,RGB(245,242,255),true);
    Text(dc,L"Локальные визуальные настройки и оверлей",238,87,13,RGB(145,145,165));
    RECT card{238,125,738,430}; Round(dc,card,RGB(24,25,37),16);
    if(g_tab==0) {
        Text(dc,L"БЫСТРЫЙ ДОСТУП",260,148,12,RGB(155,145,180),true);
        Text(dc,L"Настрой функции под свой экран",260,165,19,RGB(238,235,248),true);
        Text(dc,L"Текущий профиль:",260,280,13,RGB(150,150,170));
        Text(dc,g_profile?L"16:10":L"4:3",260,302,24,g_accent,true);
        Text(dc,L"F6  —  прицел     F7  —  снег     F8  —  оверлей",260,380,12,RGB(145,145,165));
    } else if(g_tab==1) {
        Text(dc,L"ВЫБЕРИ СООТНОШЕНИЕ СТОРОН",260,150,13,RGB(160,150,185),true);
        Text(dc,L"4:3  •  1440 × 1080",260,270,18,RGB(230,225,245),true);
        Text(dc,L"16:10  •  1440 × 900",260,300,18,RGB(230,225,245),true);
        Text(dc,L"Это сохранённый профиль. Разрешение BlueStacks\nавтоматически пока не меняется.",260,365,12,RGB(245,190,120));
    } else if(g_tab==2) {
        Text(dc,L"ПРЕДПРОСМОТР",260,150,12,RGB(160,150,185),true);
        int cx=485,cy=280,s=g_size;
        HPEN p=CreatePen(PS_SOLID,2,g_accent); auto old=SelectObject(dc,p);
        MoveToEx(dc,cx-s,cy,nullptr);LineTo(dc,cx-5,cy);
        MoveToEx(dc,cx+5,cy,nullptr);LineTo(dc,cx+s,cy);
        MoveToEx(dc,cx,cy-s,nullptr);LineTo(dc,cx,cy-5);
        MoveToEx(dc,cx,cy+5,nullptr);LineTo(dc,cx,cy+s);
        Ellipse(dc,cx-2,cy-2,cx+3,cy+3); SelectObject(dc,old);DeleteObject(p);
        Text(dc,L"Размер прицела:",260,365,13,RGB(150,150,170));
        wchar_t t[32]; wsprintfW(t,L"%d px",g_size); Text(dc,t,390,365,13,RGB(235,230,250),true);
    } else if(g_tab==3) {
        Text(dc,L"ЭФФЕКТЫ ОВЕРЛЕЯ",260,150,12,RGB(160,150,185),true);
        Text(dc,L"Снежинки",260,215,20,RGB(238,235,248),true);
        Text(dc,L"Лёгкая анимация поверх рабочего стола / игры",260,245,13,RGB(145,145,165));
        Text(dc,L"Оверлей не взаимодействует с игровым процессом.",260,330,12,RGB(145,145,165));
    } else {
        Text(dc,L"ГОРЯЧИЕ КЛАВИШИ",260,155,12,RGB(160,150,185),true);
        Text(dc,L"F6  —  включить / выключить прицел",260,205,15,RGB(230,225,245));
        Text(dc,L"F7  —  включить / выключить снежинки",260,240,15,RGB(230,225,245));
        Text(dc,L"F8  —  показать / скрыть оверлей",260,275,15,RGB(230,225,245));
        Text(dc,L"Настройки сохраняются в settings.ini",260,350,13,RGB(145,145,165));
    }
}
static void MakeOverlay(HWND owner) {
    // A compact transparent topmost overlay. Black is color-keyed.
    static bool registered=false;
    if(!registered) {
        WNDCLASSW c{}; c.lpfnWndProc=[](HWND h,UINT m,WPARAM w,LPARAM l)->LRESULT {
            if(m==WM_PAINT){
                PAINTSTRUCT ps{}; HDC dc=BeginPaint(h,&ps); RECT r{};GetClientRect(h,&r);
                if(g_snow){HBRUSH b=CreateSolidBrush(RGB(245,245,255));auto o=SelectObject(dc,b);
                    for(auto &f:flakes) Ellipse(dc,(int)f.x,(int)f.y,(int)(f.x+f.r*2),(int)(f.y+f.r*2));
                    SelectObject(dc,o);DeleteObject(b);}
                if(g_crosshair){int x=(r.right-r.left)/2,y=(r.bottom-r.top)/2,s=g_size;
                    HPEN p=CreatePen(PS_SOLID,2,g_accent);auto o=SelectObject(dc,p);
                    MoveToEx(dc,x-s,y,nullptr);LineTo(dc,x-5,y);MoveToEx(dc,x+5,y,nullptr);LineTo(dc,x+s,y);
                    MoveToEx(dc,x,y-s,nullptr);LineTo(dc,x,y-5);MoveToEx(dc,x,y+5,nullptr);LineTo(dc,x,y+s);
                    Ellipse(dc,x-2,y-2,x+3,y+3);SelectObject(dc,o);DeleteObject(p);}
                EndPaint(h,&ps);return 0;
            }
            if(m==WM_TIMER){
                RECT r{};GetClientRect(h,&r);
                std::uniform_real_distribution<float>d(-.4f,.4f);
                for(auto&f:flakes){f.y+=f.v;f.x+=d(g_rng);if(f.y>r.bottom+5){f.y=-5;f.x=(float)(rand()%max(1,r.right));}}
                InvalidateRect(h,nullptr,FALSE);return 0;
            }
            if(m==WM_ERASEBKGND)return 1;
            return DefWindowProcW(h,m,w,l);
        };
        c.hInstance=g_inst;c.lpszClassName=L"S2VTOverlay";RegisterClassW(&c);registered=true;
    }
    if(!g_overlayOn) return;
    int w=GetSystemMetrics(SM_CXSCREEN),h=GetSystemMetrics(SM_CYSCREEN);
    if(flakes.empty()){for(int i=0;i<70;i++)flakes.push_back({(float)(rand()%max(1,w)),(float)(rand()%max(1,h)),1.0f+(rand()%15)/10.0f,1.0f+(rand()%3)});}
    HWND ov=FindWindowW(L"S2VTOverlay",L"Visual Overlay");
    if(!ov) ov=CreateWindowExW(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW,L"S2VTOverlay",L"Visual Overlay",WS_POPUP,0,0,w,h,owner,nullptr,g_inst,nullptr);
    SetLayeredWindowAttributes(ov,RGB(0,0,0),255,LWA_COLORKEY);
    SetTimer(ov,1,33,nullptr);ShowWindow(ov,SW_SHOWNOACTIVATE);
}
static void HideOverlay(HWND owner){HWND ov=FindWindowW(L"S2VTOverlay",L"Visual Overlay");if(ov)ShowWindow(ov,SW_HIDE);g_overlayOn=false;}
static void Refresh(HWND h){BuildControls(h);InvalidateRect(h,nullptr,TRUE);Save();}
static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l) {
    switch(m){
    case WM_CREATE: Load(); return 0;
    case WM_SIZE: InvalidateRect(h,nullptr,TRUE);return 0;
    case WM_DRAWITEM:{
        auto d=(DRAWITEMSTRUCT*)l; int id=(int)d->CtlID;
        COLORREF c=(id==ID_PROFILE43&&g_profile==0)||(id==ID_PROFILE1610&&g_profile==1)?RGB(83,48,122):RGB(43,43,61);
        if(id==ID_TOGGLE_AIM&&g_crosshair)c=RGB(68,48,98);
        if(id==ID_TOGGLE_SNOW&&g_snow)c=RGB(68,48,98);
        Round(d->hDC,d->rcItem,c,10);SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,RGB(242,238,252));
        wchar_t txt[128]{};GetWindowTextW(d->hwndItem,txt,128);
        DrawTextW(d->hDC,txt,-1,&d->rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        return TRUE;
    }
    case WM_PAINT:{PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);Paint(dc,r);EndPaint(h,&ps);return 0;}
    case WM_COMMAND:{
        int id=LOWORD(w);
        if(id>=ID_TAB_HOME&&id<=ID_TAB_SETTINGS){g_tab=id-ID_TAB_HOME;Refresh(h);return 0;}
        switch(id){
        case ID_TOGGLE_AIM:g_crosshair=!g_crosshair;break;
        case ID_TOGGLE_SNOW:g_snow=!g_snow;break;
        case ID_TOGGLE_OVERLAY:g_overlayOn=!g_overlayOn;if(g_overlayOn)MakeOverlay(h);else HideOverlay(h);break;
        case ID_PROFILE43:g_profile=0;break;case ID_PROFILE1610:g_profile=1;break;
        case ID_COLOR:g_accent=(g_accent==RGB(164,105,255))?RGB(80,255,190):RGB(164,105,255);break;
        case ID_SIZE_MINUS:g_size=std::max(8,g_size-2);break;case ID_SIZE_PLUS:g_size=std::min(50,g_size+2);break;
        case ID_RESET:g_crosshair=true;g_snow=true;g_profile=0;g_size=22;g_accent=RGB(164,105,255);break;
        case ID_APPLY:Save();MessageBoxW(h,L"Профиль сохранён. Разрешение BlueStacks нужно настроить отдельно.",L"Standoff 2 Visual Tool",MB_OK|MB_ICONINFORMATION);break;
        default:break;
        }Refresh(h);if(g_overlayOn){HideOverlay(h);g_overlayOn=true;MakeOverlay(h);}return 0;
    }
    case WM_KEYDOWN:
        if(w==VK_F6)g_crosshair=!g_crosshair;
        else if(w==VK_F7)g_snow=!g_snow;
        else if(w==VK_F8){g_overlayOn=!g_overlayOn;if(g_overlayOn)MakeOverlay(h);else HideOverlay(h);}
        else return DefWindowProcW(h,m,w,l);
        Save();InvalidateRect(h,nullptr,TRUE);if(g_overlayOn){HideOverlay(h);g_overlayOn=true;MakeOverlay(h);}return 0;
    case WM_DESTROY:HideOverlay(h);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,PWSTR,int show){
    g_inst=hi;WNDCLASSW c{};c.lpfnWndProc=Proc;c.hInstance=hi;c.hCursor=LoadCursor(nullptr,IDC_ARROW);
    c.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);c.lpszClassName=L"S2VTMain";RegisterClassW(&c);
    g_hwnd=CreateWindowExW(0,L"S2VTMain",L"Standoff 2 Visual Tool",WS_OVERLAPPEDWINDOW&~WS_THICKFRAME,
        CW_USEDEFAULT,CW_USEDEFAULT,790,540,nullptr,nullptr,hi,nullptr);
    if(!g_hwnd)return 1;ShowWindow(g_hwnd,show);UpdateWindow(g_hwnd);
    // Create sidebar navigation buttons on top of painted sidebar.
    Button(g_hwnd,L"Главная",ID_TAB_HOME,12,105,186,44);
    Button(g_hwnd,L"Растяжение",ID_TAB_STRETCH,12,157,186,44);
    Button(g_hwnd,L"Прицел AWM",ID_TAB_AIM,12,209,186,44);
    Button(g_hwnd,L"Эффекты",ID_TAB_EFFECTS,12,261,186,44);
    Button(g_hwnd,L"Настройки",ID_TAB_SETTINGS,12,313,186,44);
    BuildControls(g_hwnd);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return (int)msg.wParam;
}
