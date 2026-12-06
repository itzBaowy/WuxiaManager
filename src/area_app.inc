// App members: UI broadcast, per-browser state machine, and local integration fixture.
void AreaControls() {
    for(auto h:{accountsTab,gamesTab,gridButton,fresh})if(h)EnableWindow(h,!areaBatchActive);
    for(auto& g:gameProcesses)if(g.focusButton)EnableWindow(g.focusButton,!areaBatchActive);
}
void UpdateAreaBatch() {
    if(!areaBatchActive)return;
    unsigned total=0,done=0,selectedCount=0;
    for(auto& g:gameProcesses)if(g.areaRequest==areaBatchToken){
        ++total;
        if(g.areaResult==bhl::AreaResult::Pending&&GetTickCount64()-areaBatchStarted>35000){
            g.areaResult=bhl::AreaResult::Timeout;
            RefreshGameLabel(g);
        }
        if(g.areaResult!=bhl::AreaResult::Pending)++done;
        if(g.areaResult==bhl::AreaResult::Selected)++selectedCount;
    }
    Status(L"Khu "+std::to_wstring(areaTarget)+L": đã bấm chọn "+std::to_wstring(selectedCount)+L"/"+std::to_wstring(total)
        +L" · kết quả khác "+std::to_wstring(done-selectedCount)+L" · đang chờ "+std::to_wstring(total-done));
    if(done==total){areaBatchActive=false;AreaControls();}
}
void BeginAreaBatch() {
    auto target=bhl::ParseArea(Text(areaInput));
    if(!target){Status(L"Nhập số khu từ 1 đến 50 theo bảng khu của build hiện tại.");return;}
    AreaBatch batch{target,{}};
    for(const auto& g:gameProcesses)if(g.active&&!g.stopping)batch.panels.push_back(g.panel);
    if(batch.panels.empty()){Status(L"Chưa có game đang mở để đổi khu.");return;}
    areaBatches.push_back(std::move(batch));
    if(!areaBatchActive)DispatchAreaBatch();
}
void DispatchAreaBatch() {
    auto batch=std::move(areaBatches.front());areaBatches.pop_front();
    areaTarget=batch.target;areaBatchToken=areaBatchToken%65535+1;
    areaBatchActive=true;areaBatchStarted=GetTickCount64();AreaControls();
    for(auto& g:gameProcesses)if(g.active&&!g.stopping&&
        std::find(batch.panels.begin(),batch.panels.end(),g.panel)!=batch.panels.end()){
        g.areaRequest=areaBatchToken;g.areaResult=bhl::AreaResult::Pending;
        if(!g.areaCapable)g.areaResult=bhl::AreaResult::Unsupported;
        else if(!g.child||!IsWindow(g.child)||!PostMessageW(g.child,AreaRequestMessage,areaBatchToken,areaTarget))g.areaResult=bhl::AreaResult::Closed;
        RefreshGameLabel(g);
    }
    SetTimer(window,3,250,nullptr);UpdateAreaBatch();
}
void AreaReply(HWND panel,unsigned token,bhl::AreaResult result) {
    if(!areaBatchActive||token!=areaBatchToken||result==bhl::AreaResult::Pending)return;
    for(auto& g:gameProcesses)if(g.panel==panel&&g.areaRequest==token&&g.areaResult==bhl::AreaResult::Pending){
        g.areaResult=result;RefreshGameLabel(g);
        UpdateAreaBatch();return;
    }
}
void SendAreaReply(unsigned token,bhl::AreaResult result) {
    if(hostWindow&&IsWindow(hostWindow))PostMessageW(GetAncestor(hostWindow,GA_ROOT),AreaReplyMessage,
        reinterpret_cast<WPARAM>(hostWindow),static_cast<LPARAM>((static_cast<UINT_PTR>(token)<<16)|static_cast<unsigned>(result)));
}
void FinishArea(bhl::AreaResult result,const std::wstring& reason={}) {
    if(!areaActive)return;
    areaActive=false;
    KillTimer(window,6);
    areaCapturePending=false;
    Resize();
    if(!areaReport.empty()){
        auto escaped=bhl::JsString(reason.empty()?bhl::AreaResultText(result):reason);std::string ascii;for(auto c:escaped)ascii+=static_cast<char>(c);
        std::ofstream out(areaReport,std::ios::binary);
        out<<"{\"version\":\"1.11.8\",\"targetArea\":"<<areaTarget
           <<",\"directRequest\":false,\"selectedInGameUI\":"<<(result==bhl::AreaResult::Selected?"true":"false")
           <<",\"confirmed\":false,\"result\":"<<static_cast<unsigned>(result)<<",\"message\":"<<ascii<<"}\n";
    }
    Status(L"Khu "+std::to_wstring(areaTarget)+L": "+(reason.empty()?bhl::AreaResultText(result):reason));
    SendAreaReply(areaToken,result);
    if(requestPanel&&!panelTargets.empty())SetTimer(window,6,150,nullptr);
}
void DispatchPanelTarget() {
    if(areaActive||panelTargets.empty())return;
    auto target=panelTargets.front();panelTargets.pop_front();
    BeginArea(++areaBatchToken,target);
    if(!areaActive&&!panelTargets.empty())SetTimer(window,6,150,nullptr);
}
void BeginArea(unsigned token,unsigned target) {
    if(!token||!target||target>bhl::MaxArea||(!hostWindow&&!requestPanel))return;
    if(areaActive||busy||!web){Status(L"Game đang bận.");SendAreaReply(token,bhl::AreaResult::Busy);return;}
    areaToken=token;areaTarget=target;areaActive=true;areaMenuClicked=false;
    areaStarted=GetTickCount64();areaSelectedAt=0;areaCapturePending=false;
    web->ExecuteScript(L"globalThis.BhlEco?.interact()",nullptr);
    Resize();SetTimer(window,6,150,nullptr);
}
void CheckAreaView(unsigned token,std::function<void(long,long)> action) {
    HRESULT hr=web->ExecuteScript(areaFixture?L"'READY|'+innerWidth+'|'+innerHeight":
        L"globalThis.bhlAreaView?.()==='READY'&&document.querySelector('canvas')?'READY|'+innerWidth+'|'+innerHeight:'NOT_WORLD'",Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
        [this,token,action=std::move(action)](HRESULT error,LPCWSTR raw)->HRESULT{
            if(closing||!areaActive||token!=areaToken)return S_OK;
            if(FAILED(error)||!raw){FinishArea(bhl::AreaResult::BrowserError);return S_OK;}
            auto state=bhl::JsonStringValue(raw);
            if(!state.starts_with(L"READY|")){FinishArea(bhl::AreaResult::NotWorld);return S_OK;}
            auto sep=state.find(L'|',6);if(sep==state.npos){FinishArea(bhl::AreaResult::BrowserError);return S_OK;}
            long width=wcstol(state.c_str()+6,nullptr,10),height=wcstol(state.c_str()+sep+1,nullptr,10);
            if(width<=0||height<=0||width>16384||height>16384){FinishArea(bhl::AreaResult::BrowserError);return S_OK;}
            action(width,height);return S_OK;
        }).Get());
    if(FAILED(hr))FinishArea(bhl::AreaResult::BrowserError);
}
void CaptureArea() {
    web->ExecuteScript(L"globalThis.BhlEco?.interact()",nullptr);
    areaCapturePending=true;auto token=areaToken;
    CheckAreaView(token,[this,token](long width,long height){
        areaWidth=width;areaHeight=height;ComPtr<IStream> stream;
        if(FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream))){FinishArea(bhl::AreaResult::BrowserError);return;}
        HRESULT hr=web->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG,stream.Get(),
            Callback<ICoreWebView2CapturePreviewCompletedHandler>([this,token,stream](HRESULT error)->HRESULT{
                if(closing||!areaActive||token!=areaToken)return S_OK;
                areaCapturePending=false;STATSTG stat{};HGLOBAL memory{};
                if(FAILED(error)||FAILED(stream->Stat(&stat,STATFLAG_NONAME))||stat.cbSize.QuadPart>32*1024*1024||
                    FAILED(GetHGlobalFromStream(stream.Get(),&memory))){FinishArea(bhl::AreaResult::BrowserError);return S_OK;}
                auto data=static_cast<unsigned char*>(GlobalLock(memory));if(!data){FinishArea(bhl::AreaResult::BrowserError);return S_OK;}
                std::vector<unsigned char> png(data,data+static_cast<size_t>(stat.cbSize.QuadPart));GlobalUnlock(memory);
                auto target=areaTarget;areaFutureToken=token;
                areaFuture=std::async(std::launch::async,[png=std::move(png),target,width=areaWidth]()mutable{return bhl::ReadAreaScreen(std::move(png),target,width);});return S_OK;
            }).Get());
        if(FAILED(hr))FinishArea(bhl::AreaResult::BrowserError);
    });
}
void ClickArea(const bhl::AreaScreen& screen,double x,double y,bool isTarget) {
    auto token=areaToken;areaCapturePending=true;auto capturedW=areaWidth,capturedH=areaHeight;
    CheckAreaView(token,[this,token,screen,x,y,isTarget,capturedW,capturedH](long width,long height){
        if(width!=capturedW||height!=capturedH||!screen.width||!screen.height){FinishArea(bhl::AreaResult::Resized);return;}
        double cssX=x*width/screen.width,cssY=y*height/screen.height;
        if(cssX<0||cssY<0||cssX>=width||cssY>=height){FinishArea(bhl::AreaResult::Unreadable);return;}
        auto coords=L",\"x\":"+std::to_wstring(cssX)+L",\"y\":"+std::to_wstring(cssY)+L",\"button\":\"left\",\"clickCount\":1}";
        auto down=L"{\"type\":\"mousePressed\""+coords,up=L"{\"type\":\"mouseReleased\""+coords;
        HRESULT hr=web->CallDevToolsProtocolMethod(L"Input.dispatchMouseEvent",down.c_str(),
            Callback<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>([this,token,up,isTarget](HRESULT error,LPCWSTR)->HRESULT{
                // Always release a pressed pointer even if cancellation arrived in the meantime.
                if(closing||!web)return S_OK;
                HRESULT release=web->CallDevToolsProtocolMethod(L"Input.dispatchMouseEvent",up.c_str(),
                    Callback<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>([this,token,error,isTarget](HRESULT released,LPCWSTR)->HRESULT{
                        if(closing||!areaActive||token!=areaToken)return S_OK;
                        areaCapturePending=false;
                        if(FAILED(error)||FAILED(released))FinishArea(bhl::AreaResult::BrowserError);
                        else if(isTarget)areaSelectedAt=GetTickCount64();
                        else areaMenuClicked=true;
                        return S_OK;
                    }).Get());
                if(FAILED(release)&&areaActive&&areaToken==token)FinishArea(bhl::AreaResult::BrowserError);
                return S_OK;
            }).Get());
        if(FAILED(hr))FinishArea(bhl::AreaResult::BrowserError);
    });
}
void PollArea() {
    if(closing)return;
    if(!areaActive){KillTimer(window,6);DispatchPanelTarget();return;}
    if(areaSelectedAt){
        // Let the game process the pointer release before restoring a small card's viewport.
        if(GetTickCount64()-areaSelectedAt>=150)FinishArea(bhl::AreaResult::Selected);
        return;
    }
    if(GetTickCount64()-areaStarted>20000){FinishArea(bhl::AreaResult::SelectedTimeout);return;}
    // Give WebView2 a rendered frame after restoring the viewport or waking an idle game.
    if(GetTickCount64()-areaStarted<350)return;
    if(areaFuture.valid()){
        if(areaFuture.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return;
        bhl::AreaScreen screen;
        try{screen=areaFuture.get();}catch(...){FinishArea(bhl::AreaResult::BrowserError);return;}
        if(areaFutureToken!=areaToken)return;
        if(!screen.error.empty()){FinishArea(bhl::AreaResult::BrowserError,screen.error);return;}
        if(screen.grid&&screen.target){ClickArea(screen,screen.targetX,screen.targetY,true);return;}
        if(!screen.blocker.empty()){FinishArea(bhl::AreaResult::Blocked,screen.blocker);return;}
        if(!areaMenuClicked&&screen.hud&&!screen.grid){ClickArea(screen,screen.hudX,screen.hudY,false);return;}
    }
    if(!areaCapturePending&&!areaFuture.valid())CaptureArea();
}
void StartAreaFixture() {
    std::wstring page=LR"HTML(<!doctype html><meta charset='utf-8'><style>
body{font:22px 'Segoe UI';background:#eee;color:#111}#hud{position:fixed;right:14px;top:100px;width:70px;height:40px}
#label{position:fixed;right:18px;top:145px;font-size:20px}#grid{display:none;position:fixed;left:80px;top:240px;grid-template-columns:repeat(10,80px);gap:8px 6px}
#grid button{height:44px;font:bold 24px 'Segoe UI';text-align:left;color:#111;background:white;padding-left:6px}
#foot{display:none;position:fixed;left:80px;top:505px;font-size:18px}
#reason{position:fixed;left:80px;top:195px;font-size:20px}</style><h1 id='card'>)HTML"+startupLoginCard+LR"HTML(</h1>
<button id='hud' onclick='toggle()'>Khu</button><span id='label'>Khu 15</span><div id='reason'></div><div id='grid'></div><div id='foot'>Đổi xong chờ 60 giây · bảo hộ 30 giây</div>
<script>window.fixtureTicks=0;window.fixtureArea=15;window.fixtureRequests=0;
setInterval(()=>++window.fixtureTicks,100);
function toggle(){let grid=document.querySelector('#grid');grid.style.display=grid.style.display==='grid'?'none':'grid';
document.querySelector('#foot').style.display=grid.style.display==='grid'?'block':'none';
document.querySelector('#reason').textContent=''}
for(let n=1;n<=50;n++){let b=document.createElement('button');b.textContent=n;b.onclick=()=>{
++fixtureRequests;if(n!==(fixtureRequests===1?22:23)){fixtureRequests=99;return;}if(fixtureRequests>1)return;setTimeout(()=>{fixtureArea=n;document.querySelector('#label').textContent='Khu '+n;document.querySelector('#grid').style.display='none';document.querySelector('#foot').style.display='none'},200)};
document.querySelector('#grid').append(b)}</script>)HTML";
    web->NavigateToString(page.c_str());SetTimer(window,4,250,nullptr);
}
void WriteAreaSmoke(bool passed) {
    std::ofstream out(areaSmokeReport,std::ios::binary);
    out<<"{\"version\":\"1.11.8\",\"passed\":"<<(passed?"true":"false")
        <<",\"localFixtureOnly\":true,\"areas\":[";
    for(size_t i=0;i<gameProcesses.size();++i){if(i)out<<',';out<<gameProcesses[i].fixtureArea;}
    out<<"],\"selectionCounts\":[";for(size_t i=0;i<gameProcesses.size();++i){if(i)out<<',';out<<gameProcesses[i].fixtureRequests;}out<<"]}\n";out.close();PostMessageW(window,WM_CLOSE,0,0);
}
void PollAreaSmoke() {
    if(GetTickCount64()-hostSmokeStarted>65000){WriteAreaSmoke(false);return;}
    if(gameProcesses.size()!=2)return;
    auto&a=gameProcesses[0];auto&b=gameProcesses[1];
    if(areaSmokeStage==0&&a.child&&b.child&&a.areaCapable&&b.areaCapable&&a.ticks>2&&b.ticks>2){
        focusedGame=0;Resize(); // The other fixture remains a background card.
        SetWindowTextW(areaInput,L"22");BeginAreaBatch();
        SetWindowTextW(areaInput,L"23");BeginAreaBatch();areaSmokeStage=1;
    }else if(areaSmokeStage==1&&!areaBatchActive&&areaBatches.empty()){
        if(a.areaResult!=bhl::AreaResult::Selected||b.areaResult!=bhl::AreaResult::Selected){WriteAreaSmoke(false);return;}
        if(a.fixtureRequests<2||b.fixtureRequests<2)return;
        WriteAreaSmoke(a.fixtureRequests==2&&b.fixtureRequests==2&&a.fixtureArea==22&&b.fixtureArea==22);
    }
}
