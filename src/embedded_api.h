// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
// Included once, after the common controller. All DirectX/Win32 state stays
// on the engine thread; the host only exchanges bounded messages and snapshots.
static int runRouter(HINSTANCE,int);
static std::mutex embeddedMutex;
static std::deque<std::wstring> embeddedCommands;
static std::wstring embeddedTelemetry,embeddedSnapshot;
static std::atomic<int> embeddedState{0}; // stopped, starting, ready, stopping
static std::atomic<bool> embeddedStop{false};
static std::atomic<DWORD> embeddedThreadId{0};
static ULONGLONG snapshotAt=0;

void embeddedAlert(const std::wstring& message){status(message);}
static std::wstring windowText(HWND h){
    if(!h)return L"";
    int n=GetWindowTextLengthW(h);std::wstring s(static_cast<size_t>(n)+1,L'\0');
    GetWindowTextW(h,s.data(),n+1);s.resize(static_cast<size_t>(n));return s;
}
static std::wstring cleanLine(std::wstring text){for(auto&c:text)if(c==L'\r'||c==L'\n'||c==L'\t')c=L' ';return text;}
static void embeddedPublish(){
    syncSettings();
    std::wstring s=L"SVR2\n"+std::to_wstring(static_cast<unsigned>(bridgeReply())&65535)+L"\n"+
        std::to_wstring(sourceIndex)+L"\t"+std::to_wstring(targetFps)+L"\t"+std::to_wstring(autoCar)+L"\t"+
        std::to_wstring(SendMessageW(delayBox,BM_GETCHECK,0,0)==BST_CHECKED)+L"\n";
    for(int i=0;i<2;++i){
        auto&o=outputs[i];auto&im=o.image;
        s+=std::to_wstring(o.display)+L"\t"+std::to_wstring(o.mirror)+L"\t"+std::to_wstring((int)im.filter)+L"\t"+
        std::to_wstring((int)im.aspect)+L"\t"+std::to_wstring(im.brightness)+L"\t"+std::to_wstring(im.contrast)+L"\t"+
        std::to_wstring(im.gamma)+L"\t"+std::to_wstring(im.sharpness)+L"\t"+cleanLine(windowText(sceneLabel[i]))+L"\n";
    }
    s+=cleanLine(windowText(statusLabel))+L"\n"+cleanLine(windowText(carLabel))+L"\n"+cleanLine(windowText(carStatus))+L"\n"+
        cleanLine(currentCar?widen(currentCar->key()):L"")+L"\n"+cleanLine(profileRoot.wstring())+L"\n";
    for(auto&m:monitors)s+=cleanLine(m.name)+L"\t"+cleanLine(monName(m))+L"\n";
    std::lock_guard<std::mutex> l(embeddedMutex);embeddedSnapshot=std::move(s);
}
static void embeddedPreviewState(){embeddedPublish();}
static std::vector<std::wstring> splitCommand(std::wstring_view command){
    std::vector<std::wstring> args;
    while(true){auto n=command.find(L'\t');args.emplace_back(command.substr(0,n));if(n==command.npos)break;command.remove_prefix(n+1);if(args.size()>20)return {};}
    return args;
}
static std::optional<int> parsedInt(const std::wstring& s,int lo,int hi){
    try{size_t n=0;int x=std::stoi(s,&n);if(n==s.size()&&x>=lo&&x<=hi)return x;}catch(const std::exception&){}return {};
}
static void embeddedFeed(const std::wstring& text){
    std::string packet;packet.reserve(text.size());for(auto ch:text){if(ch>127)return;packet.push_back(static_cast<char>(ch));}
    if(packet.size()>svr::bridge::MaxPacket)return;
    COPYDATASTRUCT data{svr::bridge::MessageId,static_cast<DWORD>(packet.size()),packet.data()};
    handleBridge(&data); // private call, not a window IPC
}
static bool embeddedIniPath(const std::wstring& text){
    std::filesystem::path p(text);
    return p.is_absolute()&&p.wstring().size()<MAX_PATH&&svr::profiles::isIni(p);
}
static void embeddedHandle(const std::wstring& command){
    const auto a=splitCommand(command);if(a.empty())return;
    const auto& cmd=a[0];auto n=[&](size_t i,int lo,int hi)->std::optional<int>{return i<a.size()?parsedInt(a[i],lo,hi):std::nullopt;};
    if(cmd==L"STOP"){
        bool selecting=selector||pendingSelect>=0;KillTimer(mainWindow,33);pendingSelect=-1;
        if(selector)DestroyWindow(selector);if(running)stopOutputs();else if(selecting)status(L"Point selection cancelled.");return;
    }
    if(cmd==L"AUTO_STOP"){if(running)stopOutputs();return;}
    if(cmd==L"SHOW_EDITOR"){if(selector)raiseSelector();return;}
    if(bridgeBusy()){if(cmd!=L"AUTOSTART")status(L"Finish the point selection before changing settings.");return;}
    if(cmd==L"START"||cmd==L"AUTOSTART"||cmd==L"RELOAD"){embeddedFeed(command);return;}
    if(cmd==L"IMAGE"&&a.size()==8){
        auto i=n(1,0,1),f=n(2,0,2),aspect=n(3,0,2),b=n(4,50,150),c=n(5,50,150),g=n(6,50,200),sh=n(7,0,100);
        if(i&&f&&aspect&&b&&c&&g&&sh){outputs[*i].image={static_cast<svr::Filter>(*f),static_cast<svr::Aspect>(*aspect),*b,*c,*g,*sh};redrawRequested=true;status(L"Image settings applied.");}return;
    }
    if(cmd==L"AUTO"&&a.size()==2){if(auto x=n(1,0,1)){SendMessageW(autoCheck,BM_SETCHECK,*x?BST_CHECKED:BST_UNCHECKED,0);autoCar=*x!=0;autoSelection.reset();pollCar();}return;}
    if(running){status(L"Stop outputs before changing display routing or saved profiles.");return;}
    if(cmd==L"REFRESH"&&a.size()==1){refreshDisplays();return;}
    if(cmd==L"SOURCE"&&a.size()==2){auto i=findMon(a[1]);if(i>=0){comboSet(sourceCombo,i);syncSettings();}return;}
    if(cmd==L"DEST"&&a.size()==3){if(auto i=n(1,0,1)){auto d=a[2].empty()?-1:findMon(a[2]);if(a[2].empty()||d>=0){comboSet(targetCombo[*i],d+1);syncSettings();}}return;}
    if(cmd==L"FPS"&&a.size()==2){if(auto x=n(1,0,2)){comboSet(fpsCombo,*x);syncSettings();}return;}
    if(cmd==L"FLIP"&&a.size()==3){auto i=n(1,0,1),x=n(2,0,1);if(i&&x){SendMessageW(flipBox[*i],BM_SETCHECK,*x?BST_CHECKED:BST_UNCHECKED,0);syncSettings();}return;}
    if(cmd==L"DELAY"&&a.size()==2){if(auto x=n(1,0,1))SendMessageW(delayBox,BM_SETCHECK,*x?BST_CHECKED:BST_UNCHECKED,0);return;}
    if(cmd==L"SELECT"&&(a.size()==2||a.size()==3)){
        if(auto i=n(1,0,1)){
            previewHost=nullptr;
            if(a.size()==3)try{
                size_t used=0;auto value=std::stoull(a[2],&used);
                if(used==a[2].size()&&value<=UINTPTR_MAX){
                    auto hwnd=reinterpret_cast<HWND>(static_cast<uintptr_t>(value));DWORD pid=0;
                    if(IsWindow(hwnd)&&GetWindowThreadProcessId(hwnd,&pid)&&pid==GetCurrentProcessId())previewHost=GetAncestor(hwnd,GA_ROOT);
                }
            }catch(...){}
            SendMessageW(mainWindow,WM_COMMAND,MAKEWPARAM(*i?ID_SELECT2:ID_SELECT1,BN_CLICKED),0);
        }return;
    }
    if(cmd==L"FOLDER"&&a.size()==3){if(auto x=n(1,0,1)){if(!a[2].empty())chooseProfileFolder(a[2],*x);}return;}
    if(cmd==L"SAVE_CAR"&&a.size()==2){
        pollCar();
        if(!currentCar||widen(currentCar->key())!=a[1]){status(L"Vehicle changed. Check the detected car and try again.");return;}
        saveForCar(false,true);return;
    }
    if(cmd==L"OPEN"&&a.size()==2&&embeddedIniPath(a[1])){
        if(loadProfile(a[1])){autoCar=false;SendMessageW(autoCheck,BM_SETCHECK,BST_UNCHECKED,0);autoSelection.reset();status(L"Profile opened in manual mode. Save for this car, then enable automatic selection.");}
        else status(L"Profile could not be opened.");return;
    }
    if(cmd==L"SAVE_AS"&&a.size()==2&&embeddedIniPath(a[1])){
        status(saveProfile(a[1])?L"Profile saved.":L"Profile could not be saved.");return;
    }
    if(cmd==L"SAVE_DEFAULT"&&a.size()==1){
        status(!defaultWriteBlocked&&svr::profiles::isDirectory(profileRoot)&&saveProfile(defaultProfile())?L"Default profile saved.":L"Default profile was not saved. Check the profile folder.");return;
    }
    status(L"Invalid or unavailable setting.");
}
static void embeddedReady(){
    embeddedPublish();int expected=1;embeddedState.compare_exchange_strong(expected,2);
}
static bool embeddedShouldStop(){return embeddedStop.load();}
static void embeddedProcess(){
    std::deque<std::wstring> cmds;std::wstring telemetry;
    {std::lock_guard<std::mutex> l(embeddedMutex);cmds.swap(embeddedCommands);telemetry.swap(embeddedTelemetry);}
    if(!telemetry.empty())embeddedFeed(telemetry);
    for(auto&c:cmds){if(embeddedStop.load())break;try{embeddedHandle(c);}catch(const std::exception&){status(L"Could not complete the requested operation.");}}
    auto now=GetTickCount64();
    if(!cmds.empty()||now-snapshotAt>=250){embeddedPublish();snapshotAt=now;}
}
static DWORD WINAPI embeddedWorker(void*){
    embeddedThreadId.store(GetCurrentThreadId());
    HMODULE module=nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<LPCWSTR>(&embeddedWorker),&module);
    // Standalone 1.0.x cannot participate in the in-process lock. Refuse to
    // start the integrated engine while a standalone controller is visible.
    int result=1;
    // Initialize WinRT only on the dedicated native capture thread.
    bool apartment=false;
    try{winrt::init_apartment(winrt::apartment_type::single_threaded);apartment=true;}catch(...){}
    try{
        outputs={};capture=Capture{};currentCar.reset();autoSelection.reset();simhubData.clear();autoCar=true;
        autoBusy=false;defaultWriteBlocked=false;pendingSelect=-1;previewHost=nullptr;profileRoot.clear();running=false;stopHotkey=false;redrawRequested=false;
        if(!FindWindowW(L"SVR_Control",nullptr))result=runRouter(module,SW_HIDE);
        else result=2;
    }catch(...){result=1;}
    // Cleanup also after an initialization exception. No operation changes
    // the host's process DPI awareness, priority, timer resolution or lifetime.
    if(selector&&IsWindow(selector))DestroyWindow(selector);
    if(imageWindow&&IsWindow(imageWindow))DestroyWindow(imageWindow);
    for(auto&o:outputs)closeOutput(o);capture=Capture{};
    if(mainWindow&&IsWindow(mainWindow))DestroyWindow(mainWindow);
    mainWindow=nullptr;selector=nullptr;imageWindow=nullptr;
    if(uiFont){DeleteObject(uiFont);uiFont=nullptr;}
    for(auto c:{MainClass,SelectClass,ViewClass,ImageClass})UnregisterClassW(c,module);
    {std::lock_guard<std::mutex> l(embeddedMutex);embeddedCommands.clear();embeddedTelemetry.clear();embeddedSnapshot=result==2?L"ERROR\nClose the standalone Router before using the integrated plugin.":result?L"ERROR\nNative engine initialization failed.":L"";}
    if(apartment)winrt::uninit_apartment();
    embeddedThreadId.store(0);embeddedState.store(0);return 0;
}
extern "C" __declspec(dllexport) int __cdecl SVR_Initialize(){
    int expected=0;
    if(!embeddedState.compare_exchange_strong(expected,1))return expected;
    embeddedStop.store(false);
    {std::lock_guard<std::mutex> l(embeddedMutex);embeddedSnapshot.clear();}
    HANDLE thread=CreateThread(nullptr,0,embeddedWorker,nullptr,0,nullptr);
    if(!thread){embeddedState.store(0);return -1;}CloseHandle(thread);return 1;
}
extern "C" __declspec(dllexport) void __cdecl SVR_Shutdown(){
    if(embeddedState.load()==0)return;embeddedState.store(3);embeddedStop.store(true);
    if(auto tid=embeddedThreadId.load())PostThreadMessageW(tid,WM_NULL,0,0);
}
extern "C" __declspec(dllexport) int __cdecl SVR_Command(const wchar_t* text,int length){
    if(!text||length<=0||length>4096||embeddedState.load()!=2)return 0;
    try{
        std::wstring cmd(text,static_cast<size_t>(length));if(cmd.find(L'\0')!=cmd.npos)return 0;
        {std::lock_guard<std::mutex> l(embeddedMutex);
            if(embeddedState.load()!=2)return 0;
            if(cmd==L"OFFLINE"||cmd.rfind(L"GAME\t",0)==0)embeddedTelemetry=std::move(cmd);
            else {if(embeddedCommands.size()>=64)return 0;embeddedCommands.push_back(std::move(cmd));}}
        if(auto tid=embeddedThreadId.load())PostThreadMessageW(tid,WM_NULL,0,0);
        return 1;
    }catch(...){return 0;}
}
extern "C" __declspec(dllexport) int __cdecl SVR_GetState(wchar_t* out,int capacity){
    if(!out||capacity<=0)return 0;
    int phase=embeddedState.load();if(phase==1||phase==3)return 0;
    std::lock_guard<std::mutex> l(embeddedMutex);
    if(embeddedSnapshot.size()>=static_cast<size_t>(capacity))return 0;
    std::copy(embeddedSnapshot.begin(),embeddedSnapshot.end(),out);out[embeddedSnapshot.size()]=0;
    return static_cast<int>(embeddedSnapshot.size());
}
