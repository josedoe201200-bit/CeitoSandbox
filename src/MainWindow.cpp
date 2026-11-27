#include "MainWindow.h"
#include "WindowsSandboxLauncher.h"

#include <Windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cwctype>
#include <filesystem>
#include <iterator>

namespace {
constexpr wchar_t kClassName[] = L"CeitoSandboxMainWindow";
constexpr int kNew=1001, kDestroy=1002, kRun=1003, kBrowse=1004, kSessionBase=1100, kFileList=1200;
constexpr int kThemeBase=1300, kHome=1400, kSettings=1401, kMotion=1402, kFontSize=1403, kAnimationTimer=1, kAppIcon=101;

struct Palette { COLORREF background, sidebar, card, cardAlt, border, text, muted, accent, accentSoft, button, green; };
constexpr std::array<Palette,4> kPalettes{{
 {RGB(13,17,25),RGB(10,14,21),RGB(22,29,41),RGB(28,37,52),RGB(43,55,73),RGB(238,243,249),RGB(147,163,182),RGB(86,178,255),RGB(23,55,81),RGB(33,44,60),RGB(77,205,153)},
 {RGB(11,19,34),RGB(8,14,26),RGB(17,31,52),RGB(24,42,68),RGB(34,57,87),RGB(232,243,255),RGB(148,174,204),RGB(71,211,221),RGB(16,59,73),RGB(25,47,72),RGB(87,218,174)},
 {RGB(25,25,28),RGB(18,18,21),RGB(36,36,41),RGB(45,45,51),RGB(62,62,69),RGB(242,242,244),RGB(166,166,174),RGB(245,166,84),RGB(75,48,26),RGB(51,51,58),RGB(105,210,159)},
 {RGB(241,244,249),RGB(230,235,243),RGB(255,255,255),RGB(246,248,252),RGB(217,224,234),RGB(29,39,54),RGB(102,116,134),RGB(40,117,194),RGB(224,239,253),RGB(238,243,249),RGB(34,154,112)}
}};
const Palette& Pal(int i) { return kPalettes[static_cast<size_t>((std::clamp)(i,0,3))]; }

bool IsSandboxSupported(const std::filesystem::path& path) {
    std::wstring ext=path.extension().wstring();
    std::transform(ext.begin(),ext.end(),ext.begin(),[](wchar_t c){return static_cast<wchar_t>(std::towlower(c));});
    return ext==L".exe"||ext==L".msi"||ext==L".bat"||ext==L".cmd"||ext==L".ps1"||ext==L".zip";
}
void RoundFill(HDC dc,const RECT& r,COLORREF color,int radius=10) {
    HBRUSH b=CreateSolidBrush(color); HGDIOBJ ob=SelectObject(dc,b),op=SelectObject(dc,GetStockObject(NULL_PEN));
    RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
    SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(b);
}
void RoundOutline(HDC dc,const RECT& r,COLORREF color,int radius=10) {
    HPEN pen=CreatePen(PS_SOLID,1,color);
    HGDIOBJ oldPen=SelectObject(dc,pen),oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
    RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
    SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);
}
void Text(HDC dc,const wchar_t* value,RECT r,HFONT font,COLORREF color,UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE) {
    HGDIOBJ old=SelectObject(dc,font); SetBkMode(dc,TRANSPARENT); SetTextColor(dc,color);
    DrawTextW(dc,value,-1,&r,flags); SelectObject(dc,old);
}
}

bool MainWindow::Create(HINSTANCE instance,int showCommand) {
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES|ICC_WIN95_CLASSES}; InitCommonControlsEx(&controls);
    LoadPreferences();
    WNDCLASSEXW wc{sizeof(wc)}; wc.lpfnWndProc=WindowProc; wc.hInstance=instance; wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(kAppIcon)); wc.hIconSm=wc.hIcon; wc.hbrBackground=nullptr;
    wc.lpszClassName=kClassName; wc.style=CS_HREDRAW|CS_VREDRAW;
    if(!RegisterClassExW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    hwnd_=CreateWindowExW(0,kClassName,L"CeitoSandbox | Entorno aislado",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,1120,780,nullptr,nullptr,instance,this);
    if(!hwnd_)return false; ShowWindow(hwnd_,showCommand); UpdateWindow(hwnd_); return true;
}

LRESULT CALLBACK MainWindow::WindowProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp) {
    MainWindow* self=reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(message==WM_NCCREATE){const auto* cs=reinterpret_cast<CREATESTRUCTW*>(lp); self=static_cast<MainWindow*>(cs->lpCreateParams);
        self->hwnd_=hwnd; SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
    return self?self->HandleMessage(message,wp,lp):DefWindowProcW(hwnd,message,wp,lp);
}

LRESULT MainWindow::HandleMessage(UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg){
    case WM_CREATE: ApplyTheme(); ApplyFonts(); CreateControls(); NewSession(); SetTimer(hwnd_,kAnimationTimer,55,nullptr); return 0;
    case WM_GETMINMAXINFO:{auto* m=reinterpret_cast<MINMAXINFO*>(lp);m->ptMinTrackSize.x=900;m->ptMinTrackSize.y=650;return 0;}
    case WM_SIZE: Layout(); return 0;
    case WM_ERASEBKGND:{RECT r{};GetClientRect(hwnd_,&r);HBRUSH b=CreateSolidBrush(Pal(themeIndex_).background);FillRect(reinterpret_cast<HDC>(wp),&r,b);DeleteObject(b);return 1;}
    case WM_PAINT:{PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd_,&ps);PaintBackground(dc);EndPaint(hwnd_,&ps);return 0;}
    case WM_TIMER: if(wp==kAnimationTimer&&animations_&&!settingsPage_){animationPhase_=(animationPhase_+1)%64;RECT c{};GetClientRect(hwnd_,&c);RECT r{c.right-84,126,c.right-52,162};InvalidateRect(hwnd_,&r,FALSE);} return 0;
    case WM_COMMAND:{int id=LOWORD(wp);
        if(id==kNew)NewSession(); else if(id==kRun)RunSelectedInSandbox(); else if(id==kBrowse)BrowseFiles(); else if(id==kDestroy)DestroyCurrentSession();
        else if(id==kHome)SetPage(false); else if(id==kSettings)SetPage(true); else if(id==kMotion)SetAnimations(!animations_);
        else if(id==kFontSize){largeText_=!largeText_;SavePreferences();ApplyFonts();Layout();}
        else if(id>=kThemeBase&&id<kThemeBase+4)SetTheme(id-kThemeBase);
        else if(id==kFileList&&HIWORD(wp)==LBN_SELCHANGE)UpdateRunButton();
        else if(id>=kSessionBase&&id<kSessionBase+1000)SelectSession(static_cast<size_t>(id-kSessionBase)); return 0;}
    case WM_DROPFILES: AcceptDroppedFiles(reinterpret_cast<HDROP>(wp)); return 0;
    case WM_CTLCOLORSTATIC:{HDC dc=reinterpret_cast<HDC>(wp);const auto& p=Pal(themeIndex_);HWND c=reinterpret_cast<HWND>(lp);
        const bool muted=c==subtitle_||c==pageSubtitle_||c==securityDetail_||c==filesCount_||c==settingsCardDetail_||c==privacyDetail_;
        SetTextColor(dc,muted?p.muted:p.text);
        if(c==status_){SetBkMode(dc,OPAQUE);SetBkColor(dc,p.card);return reinterpret_cast<LRESULT>(panelBrush_);}
        SetBkMode(dc,TRANSPARENT);return reinterpret_cast<LRESULT>(GetStockObject(NULL_BRUSH));}
    case WM_CTLCOLORLISTBOX:{HDC dc=reinterpret_cast<HDC>(wp);const auto& p=Pal(themeIndex_);SetTextColor(dc,p.text);SetBkColor(dc,p.cardAlt);return reinterpret_cast<LRESULT>(panelBrush_);}
    case WM_DRAWITEM:{const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);if(d.CtlID==kFileList)DrawFileItem(d);else DrawButton(d);return TRUE;}
    case WM_DESTROY: KillTimer(hwnd_,kAnimationTimer);SavePreferences();sessions_.clear();
        if(panelBrush_)DeleteObject(panelBrush_);if(headingFont_)DeleteObject(headingFont_);if(bodyFont_)DeleteObject(bodyFont_);if(smallFont_)DeleteObject(smallFont_);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd_,msg,wp,lp);
}

void MainWindow::CreateControls(){
    panelBrush_=CreateSolidBrush(Pal(themeIndex_).card);
    auto label=[&](const wchar_t* s,DWORD extra=0){return CreateWindowW(L"STATIC",s,WS_CHILD|WS_VISIBLE|SS_LEFT|extra,0,0,0,0,hwnd_,nullptr,nullptr,nullptr);};
    auto button=[&](const wchar_t* s,int id){return CreateWindowW(L"BUTTON",s,WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,0,0,0,0,hwnd_,reinterpret_cast<HMENU>(id),nullptr,nullptr);};
    title_=label(L"Ceito");subtitle_=label(L"WINDOWS SANDBOX");homeNav_=button(L"⌂   Inicio",kHome);settingsNav_=button(L"⚙   Configuración",kSettings);
    pageTitle_=label(L"Tu espacio aislado");pageSubtitle_=label(L"Prepara archivos y ábrelos en un entorno temporal de Windows.");
    securityTitle_=label(L"Protección activa");securityDetail_=label(L"Red y portapapeles bloqueados    ·    Entrada de solo lectura    ·    Cambios del invitado temporales");
    filesTitle_=label(L"Archivos de prueba");filesCount_=label(L"0 elementos    ·    EXE, MSI, BAT, CMD, PS1 y ZIP");
    browseButton_=button(L"Agregar archivo",kBrowse);newButton_=button(L"+ Sesión",kNew);runButton_=button(L"Iniciar en Sandbox",kRun);destroyButton_=button(L"Eliminar",kDestroy);
    fileList_=CreateWindowExW(0,L"LISTBOX",L"",WS_CHILD|WS_VISIBLE|WS_VSCROLL|LBS_NOINTEGRALHEIGHT|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOTIFY|LBS_WANTKEYBOARDINPUT,
        0,0,0,0,hwnd_,reinterpret_cast<HMENU>(kFileList),nullptr,nullptr);
    dropHint_=label(L"Suelta archivos aquí\n\nO usa «Agregar archivo» para buscarlos en tu equipo.",SS_CENTER);status_=label(L"Listo",SS_PATHELLIPSIS);
    settingsCardTitle_=label(L"Apariencia");settingsCardDetail_=label(L"Elige un tema y ajusta la interfaz a tu gusto. La selección se guarda en este equipo.");
    motionButton_=button(L"Animaciones: activadas",kMotion);fontSizeButton_=button(L"Texto: estándar",kFontSize);
    privacyTitle_=label(L"Aislamiento de Windows");privacyDetail_=label(L"Windows Sandbox se abre en otra ventana. La red permanece desactivada y la carpeta compartida es de solo lectura.",SS_LEFT);
    const wchar_t* names[]={L"Obsidiana",L"Océano",L"Grafito",L"Claro"};for(int i=0;i<4;++i)themeButtons_.push_back(button(names[i],kThemeBase+i));
    DragAcceptFiles(hwnd_,TRUE);SendMessageW(fileList_,LB_SETITEMHEIGHT,0,54);ApplyFonts();SetPage(false);Layout();
}

void MainWindow::Layout(){
    if(!hwnd_||!title_)return;RECT r{};GetClientRect(hwnd_,&r);int w=r.right,h=r.bottom;constexpr int rail=236;int x=rail+28,cw=w-x-28;
    MoveWindow(title_,24,25,184,36,TRUE);MoveWindow(subtitle_,26,62,185,22,TRUE);MoveWindow(homeNav_,14,122,208,46,TRUE);MoveWindow(settingsNav_,14,176,208,46,TRUE);
    MoveWindow(pageTitle_,x,26,cw,36,TRUE);MoveWindow(pageSubtitle_,x,65,cw,28,TRUE);
    MoveWindow(securityTitle_,x+20,126,cw-40,28,TRUE);MoveWindow(securityDetail_,x+20,157,cw-58,40,TRUE);
    MoveWindow(filesTitle_,x,232,280,30,TRUE);MoveWindow(filesCount_,x,262,360,24,TRUE);
    const bool compact=cw<700;
    const int browseW=compact?96:116,newW=compact?84:102,runW=compact?158:198,destroyW=compact?72:88,gap=compact?6:8;
    const int toolbarW=browseW+newW+runW+destroyW+gap*3;
    const int tabArea=(std::max)(80,cw-toolbarW-18);
    int n=(std::max)(1,static_cast<int>(sessionButtons_.size()));int tw=(std::min)(148,(tabArea-(n-1)*6)/n);
    int bx=x+tabArea+18,by=284;
    MoveWindow(browseButton_,bx,by,browseW,38,TRUE);bx+=browseW+gap;
    MoveWindow(newButton_,bx,by,newW,38,TRUE);bx+=newW+gap;
    MoveWindow(runButton_,bx,by,runW,38,TRUE);bx+=runW+gap;
    MoveWindow(destroyButton_,bx,by,destroyW,38,TRUE);
    for(size_t i=0;i<sessionButtons_.size();++i)MoveWindow(sessionButtons_[i],x+static_cast<int>(i)*(tw+6),284,tw,36,TRUE);
    int ly=330,lh=(std::max)(155,h-ly-62);MoveWindow(fileList_,x,ly,cw,lh,TRUE);MoveWindow(dropHint_,x+20,ly+(lh-90)/2,cw-40,90,TRUE);MoveWindow(status_,x,h-30,cw,23,TRUE);
    MoveWindow(settingsCardTitle_,x+20,126,cw-40,28,TRUE);MoveWindow(settingsCardDetail_,x+20,157,cw-40,26,TRUE);
    int gap=12,sw=(cw-40-gap*3)/4;for(size_t i=0;i<themeButtons_.size();++i)MoveWindow(themeButtons_[i],x+20+static_cast<int>(i)*(sw+gap),207,sw,52,TRUE);
    int half=(cw-52)/2;MoveWindow(motionButton_,x+20,391,half,44,TRUE);MoveWindow(fontSizeButton_,x+32+half,391,half,44,TRUE);
    MoveWindow(privacyTitle_,x+20,555,cw-40,28,TRUE);MoveWindow(privacyDetail_,x+20,587,cw-40,48,TRUE);InvalidateRect(hwnd_,nullptr,TRUE);
}

void MainWindow::PaintBackground(HDC dc){
    RECT client{};GetClientRect(hwnd_,&client);const auto& p=Pal(themeIndex_);RECT rail{0,0,236,client.bottom};RoundFill(dc,rail,p.sidebar,0);
    if(!settingsPage_){
        RECT card{264,111,client.right-27,211};RoundFill(dc,card,p.card);RoundOutline(dc,card,p.border);
        RECT badge{280,136,307,163};RoundFill(dc,badge,p.accentSoft,8);Text(dc,L"✓",badge,bodyFont_,p.accent,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        RECT list{264,322,client.right-27,client.bottom-48};RoundFill(dc,list,p.card);RoundOutline(dc,list,p.border);
        if(animations_){double wave=(1.0+std::sin(static_cast<double>(animationPhase_)*6.28318530718/64.0))/2.0;int rad=3+static_cast<int>(wave*2);HBRUSH b=CreateSolidBrush(p.green);HGDIOBJ ob=SelectObject(dc,b),op=SelectObject(dc,GetStockObject(NULL_PEN));Ellipse(dc,client.right-69-rad,144-rad,client.right-69+rad,144+rad);SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(b);}
    }else{
        RECT a{264,111,client.right-27,282},m{264,298,client.right-27,476},q{264,494,client.right-27,659};RoundFill(dc,a,p.card);RoundFill(dc,m,p.card);RoundFill(dc,q,p.card);
        RoundOutline(dc,a,p.border);RoundOutline(dc,m,p.border);RoundOutline(dc,q,p.border);
    }
    RECT footer{236,client.bottom-42,client.right,client.bottom};RoundFill(dc,footer,p.card,0);
}

void MainWindow::NewSession(){Session s;s.storage=std::make_unique<StorageVirtualizer>();std::wstring error;if(!s.storage->CreateSession(error)){SetStatus(error);return;}s.name=L"Sesión "+std::to_wstring(sessions_.size()+1);sessions_.push_back(std::move(s));SelectSession(sessions_.size()-1);}

void MainWindow::BrowseFiles(){if(active_>=sessions_.size())return;wchar_t path[MAX_PATH*4]{};constexpr wchar_t filter[]=L"Archivos compatibles\0*.exe;*.msi;*.bat;*.cmd;*.ps1;*.zip\0Todos los archivos\0*.*\0\0";
    OPENFILENAMEW d{sizeof(d)};d.hwndOwner=hwnd_;d.lpstrFilter=filter;d.lpstrFile=path;d.nMaxFile=static_cast<DWORD>(std::size(path));d.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;d.lpstrTitle=L"Agregar archivo para Windows Sandbox";if(!GetOpenFileNameW(&d))return;
    std::filesystem::path staged;std::wstring error;if(!sessions_[active_].storage->StageFile(path,staged,error)){SetStatus(error);return;}RefreshFiles();SetStatus(L"Archivo preparado. Se ejecuta solo al iniciar Windows Sandbox.");}

void MainWindow::DestroyCurrentSession(){if(sessions_.empty())return;sessions_.erase(sessions_.begin()+static_cast<std::ptrdiff_t>(active_));if(sessions_.empty()){active_=0;NewSession();return;}active_=(std::min)(active_,sessions_.size()-1);SelectSession(active_);}
void MainWindow::SelectSession(size_t index){if(index>=sessions_.size())return;active_=index;for(HWND b:sessionButtons_)DestroyWindow(b);sessionButtons_.clear();
    for(size_t i=0;i<sessions_.size();++i){std::wstring label=(i==active_?L"●  ":L"")+sessions_[i].name;HWND b=CreateWindowW(L"BUTTON",label.c_str(),WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,0,0,0,0,hwnd_,reinterpret_cast<HMENU>(kSessionBase+static_cast<int>(i)),nullptr,nullptr);SendMessageW(b,WM_SETFONT,reinterpret_cast<WPARAM>(bodyFont_),TRUE);sessionButtons_.push_back(b);}Layout();RefreshFiles();}

void MainWindow::RefreshFiles(){SendMessageW(fileList_,LB_RESETCONTENT,0,0);size_t count=0;if(active_<sessions_.size()){for(const auto& f:sessions_[active_].storage->Files()){SendMessageW(fileList_,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(f.filename().c_str()));++count;}LRESULT n=SendMessageW(fileList_,LB_GETCOUNT,0,0);if(n>0)SendMessageW(fileList_,LB_SETCURSEL,static_cast<WPARAM>(n-1),0);SetStatus(L"Carpeta de preparación: "+sessions_[active_].storage->Root().wstring());}else SetStatus(L"No hay sesiones activas.");
    SetWindowTextW(filesCount_,(std::to_wstring(count)+(count==1?L" elemento    ·    EXE, MSI, BAT, CMD, PS1 y ZIP":L" elementos    ·    EXE, MSI, BAT, CMD, PS1 y ZIP")).c_str());ShowWindow(dropHint_,count==0?SW_SHOW:SW_HIDE);InvalidateRect(fileList_,nullptr,TRUE);UpdateRunButton();}
void MainWindow::UpdateRunButton(){if(!runButton_)return;bool ok=false;if(active_<sessions_.size()&&WindowsSandboxLauncher::IsAvailable()){LRESULT s=SendMessageW(fileList_,LB_GETCURSEL,0,0);const auto& f=sessions_[active_].storage->Files();ok=s>=0&&static_cast<size_t>(s)<f.size()&&IsSandboxSupported(f[static_cast<size_t>(s)]);}EnableWindow(runButton_,ok);InvalidateRect(runButton_,nullptr,TRUE);}
void MainWindow::RunSelectedInSandbox(){if(active_>=sessions_.size())return;LRESULT s=SendMessageW(fileList_,LB_GETCURSEL,0,0);const auto& f=sessions_[active_].storage->Files();if(s<0||static_cast<size_t>(s)>=f.size()){SetStatus(L"Selecciona un archivo primero.");return;}std::wstring error;if(!WindowsSandboxLauncher::Launch(f[static_cast<size_t>(s)],sessions_[active_].storage->Root(),error)){SetStatus(error);return;}SetStatus(L"Windows Sandbox se abrió con la red y el portapapeles desactivados.");}
void MainWindow::AcceptDroppedFiles(HDROP drop){if(active_>=sessions_.size()){DragFinish(drop);return;}UINT count=DragQueryFileW(drop,0xFFFFFFFF,nullptr,0);unsigned copied=0;std::wstring last;for(UINT i=0;i<count;++i){UINT n=DragQueryFileW(drop,i,nullptr,0);std::wstring path(n+1,L'\0');DragQueryFileW(drop,i,path.data(),n+1);path.resize(n);std::filesystem::path staged;if(sessions_[active_].storage->StageFile(path,staged,last))++copied;}DragFinish(drop);RefreshFiles();if(copied)SetStatus(L"Se prepararon "+std::to_wstring(copied)+L" archivo(s). No se ejecutan en el host.");else if(!last.empty())SetStatus(last);}
void MainWindow::SetStatus(const std::wstring& s){if(status_)SetWindowTextW(status_,s.c_str());}

void MainWindow::SetPage(bool settings){settingsPage_=settings;for(int id:{kBrowse,kNew,kRun,kDestroy,kFileList})if(HWND c=GetDlgItem(hwnd_,id))ShowWindow(c,settings?SW_HIDE:SW_SHOW);
    const bool empty=active_>=sessions_.size()||sessions_[active_].storage->Files().empty();ShowWindow(dropHint_,settings||!empty?SW_HIDE:SW_SHOW);for(HWND c:{securityTitle_,securityDetail_,filesTitle_,filesCount_})ShowWindow(c,settings?SW_HIDE:SW_SHOW);
    for(HWND c:{settingsCardTitle_,settingsCardDetail_,motionButton_,fontSizeButton_,privacyTitle_,privacyDetail_})ShowWindow(c,settings?SW_SHOW:SW_HIDE);
    for(HWND b:sessionButtons_)ShowWindow(b,settings?SW_HIDE:SW_SHOW);for(HWND b:themeButtons_)ShowWindow(b,settings?SW_SHOW:SW_HIDE);
    SetWindowTextW(pageTitle_,settings?L"Personaliza Ceito":L"Tu espacio aislado");SetWindowTextW(pageSubtitle_,settings?L"Ajusta la apariencia y el movimiento de la interfaz.":L"Prepara archivos y ábrelos en un entorno temporal de Windows.");
    SetWindowTextW(motionButton_,animations_?L"Animaciones: activadas":L"Animaciones: reducidas");SetWindowTextW(fontSizeButton_,largeText_?L"Texto: grande":L"Texto: estándar");Layout();InvalidateRect(hwnd_,nullptr,TRUE);}

void MainWindow::ApplyTheme(){const auto& p=Pal(themeIndex_);if(panelBrush_)DeleteObject(panelBrush_);panelBrush_=CreateSolidBrush(p.card);if(hwnd_){InvalidateRect(hwnd_,nullptr,TRUE);for(HWND c=GetWindow(hwnd_,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT))InvalidateRect(c,nullptr,TRUE);}}
void MainWindow::ApplyFonts(){if(headingFont_)DeleteObject(headingFont_);if(bodyFont_)DeleteObject(bodyFont_);if(smallFont_)DeleteObject(smallFont_);
    headingFont_=CreateFontW(largeText_?-29:-27,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI Variable Display");
    bodyFont_=CreateFontW(largeText_?-19:-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
    smallFont_=CreateFontW(largeText_?-15:-13,0,0,0,FW_MEDIUM,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
    HWND all[]={title_,subtitle_,homeNav_,settingsNav_,pageTitle_,pageSubtitle_,securityTitle_,securityDetail_,filesTitle_,filesCount_,browseButton_,newButton_,runButton_,destroyButton_,fileList_,dropHint_,status_,settingsCardTitle_,settingsCardDetail_,motionButton_,fontSizeButton_,privacyTitle_,privacyDetail_};
    for(HWND c:all)if(c)SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>((c==title_||c==pageTitle_||c==securityTitle_||c==filesTitle_||c==settingsCardTitle_||c==privacyTitle_)?headingFont_:bodyFont_),TRUE);
    for(HWND b:themeButtons_)SendMessageW(b,WM_SETFONT,reinterpret_cast<WPARAM>(bodyFont_),TRUE);for(HWND b:sessionButtons_)SendMessageW(b,WM_SETFONT,reinterpret_cast<WPARAM>(bodyFont_),TRUE);}

void MainWindow::LoadPreferences(){wchar_t root[MAX_PATH]{};DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);if(!n||n>=MAX_PATH)return;auto path=(std::filesystem::path(root)/L"CeitoSandbox"/L"settings.ini").wstring();
    themeIndex_=(std::clamp)(static_cast<int>(GetPrivateProfileIntW(L"Appearance",L"Theme",0,path.c_str())),0,3);animations_=GetPrivateProfileIntW(L"Appearance",L"Animations",1,path.c_str())!=0;largeText_=GetPrivateProfileIntW(L"Appearance",L"LargeText",0,path.c_str())!=0;}
void MainWindow::SavePreferences(){wchar_t root[MAX_PATH]{};DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);if(!n||n>=MAX_PATH)return;auto dir=std::filesystem::path(root)/L"CeitoSandbox";std::error_code ec;std::filesystem::create_directories(dir,ec);auto path=(dir/L"settings.ini").wstring();
    WritePrivateProfileStringW(L"Appearance",L"Theme",std::to_wstring(themeIndex_).c_str(),path.c_str());WritePrivateProfileStringW(L"Appearance",L"Animations",animations_?L"1":L"0",path.c_str());WritePrivateProfileStringW(L"Appearance",L"LargeText",largeText_?L"1":L"0",path.c_str());}
void MainWindow::SetTheme(int i){themeIndex_=(std::clamp)(i,0,3);SavePreferences();ApplyTheme();ApplyFonts();InvalidateRect(hwnd_,nullptr,TRUE);}
void MainWindow::SetAnimations(bool on){animations_=on;if(motionButton_)SetWindowTextW(motionButton_,on?L"Animaciones: activadas":L"Animaciones: reducidas");SavePreferences();InvalidateRect(hwnd_,nullptr,TRUE);}

void MainWindow::DrawButton(const DRAWITEMSTRUCT& item){const auto& p=Pal(themeIndex_);int id=static_cast<int>(item.CtlID);bool disabled=(item.itemState&ODS_DISABLED)!=0,pressed=(item.itemState&ODS_SELECTED)!=0;
    bool nav=(id==kHome&&!settingsPage_)||(id==kSettings&&settingsPage_);bool tab=id>=kSessionBase&&static_cast<size_t>(id-kSessionBase)==active_;bool theme=id>=kThemeBase&&id<kThemeBase+4,chosen=theme&&id-kThemeBase==themeIndex_;
    COLORREF fill=nav||tab||chosen? p.accentSoft:p.button;if(pressed)fill=p.accentSoft;else if(id==kRun&&!disabled)fill=p.accent;else if(id==kMotion||id==kFontSize)fill=p.cardAlt;
    RECT r=item.rcItem;RoundFill(item.hDC,r,fill);RoundOutline(item.hDC,r,nav||tab||chosen||id==kRun?p.accent:p.border);
    wchar_t label[160]{};GetWindowTextW(item.hwndItem,label,static_cast<int>(std::size(label)));RECT tr=r;
    if(theme){RECT sw{r.left+12,r.top+15,r.left+32,r.top+35};RoundFill(item.hDC,sw,kPalettes[static_cast<size_t>(id-kThemeBase)].accent,6);tr.left+=38;}
    HGDIOBJ old=SelectObject(item.hDC,bodyFont_?bodyFont_:GetStockObject(DEFAULT_GUI_FONT));SetBkMode(item.hDC,TRANSPARENT);SetTextColor(item.hDC,disabled?p.muted:(id==kRun?RGB(9,23,37):p.text));DrawTextW(item.hDC,label,-1,&tr,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);SelectObject(item.hDC,old);
    }
void MainWindow::DrawFileItem(const DRAWITEMSTRUCT& item){const auto& p=Pal(themeIndex_);RECT r=item.rcItem;bool selected=(item.itemState&ODS_SELECTED)!=0;RoundFill(item.hDC,r,selected?p.accentSoft:p.cardAlt,8);wchar_t name[512]{};if(item.itemID!=static_cast<UINT>(-1))SendMessageW(item.hwndItem,LB_GETTEXT,item.itemID,reinterpret_cast<LPARAM>(name));
    std::filesystem::path file(name);std::wstring ext=file.extension().wstring();std::transform(ext.begin(),ext.end(),ext.begin(),[](wchar_t c){return static_cast<wchar_t>(std::towupper(c));});
    RECT icon{r.left+10,r.top+10,r.left+44,r.bottom-10};RoundFill(item.hDC,icon,p.accentSoft,7);Text(item.hDC,L"FILE",icon,smallFont_,p.accent,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    RECT title{r.left+57,r.top+4,r.right-140,r.top+30},detail{r.left+57,r.top+27,r.right-140,r.bottom-3},tag{r.right-112,r.top,r.right-14,r.bottom};
    Text(item.hDC,name,title,bodyFont_,p.text);std::wstring detailText=ext.empty()?L"Archivo preparado":ext+L" · preparado para el invitado";Text(item.hDC,detailText.c_str(),detail,smallFont_,p.muted);Text(item.hDC,L"Listo para abrir",tag,smallFont_,p.accent,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);}
