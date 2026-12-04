// App members: UI broadcast, per-browser state machine, and local integration fixture.
void AreaControls() {
    for(auto h:{areaApply,areaInput,accountsTab,gamesTab,gridButton,fresh})if(h)EnableWindow(h,!areaBatchActive);
    if(areaCancel)EnableWindow(areaCancel,areaBatchActive);
    for(auto& g:gameProcesses)if(g.focusButton)EnableWindow(g.focusButton,!areaBatchActive);
}
void UpdateAreaBatch() {
    if(!areaBatchActive)return;
    unsigned total=0,done=0,ok=0,unconfirmed=0;
    for(auto& g:gameProcesses)if(g.areaRequest==areaBatchToken){
        ++total;
        if(g.areaResult==bhl::AreaResult::Pending&&GetTickCount64()-areaBatchStarted>35000){
            g.areaResult=bhl::AreaResult::Timeout;
            if(g.child)PostMessageW(g.child,AreaCancelMessage,areaBatchToken,0);
            if(g.label)SetWindowTextW(g.label,(g.name+L" — "+bhl::AreaResultText(g.areaResult)).c_str());
        }
        if(g.areaResult!=bhl::AreaResult::Pending)++done;
        if(g.areaResult==bhl::AreaResult::SentUnconfirmed)++unconfirmed;
        if(g.areaResult==bhl::AreaResult::Success||g.areaResult==bhl::AreaResult::Already)++ok;
    }
    Status(L"Khu "+std::to_wstring(areaTarget)+L": "+std::to_wstring(ok)+L"/"+std::to_wstring(total)+
        L" đã xác nhận · "+std::to_wstring(unconfirmed)+L" đã gửi chưa xác nhận · "+std::to_wstring(done-ok-unconfirmed)+L" chưa đổi · "+std::to_wstring(total-done)+L" đang chờ.");
    if(done==total){areaBatchActive=false;AreaControls();}
}
void BeginAreaBatch() {
    if(areaBatchActive)return;
    auto target=bhl::ParseArea(Text(areaInput));
    if(!target){Status(L"Nhập số khu từ 1 đến 50 theo bảng khu của build hiện tại.");return;}
    bool any=false;for(const auto& g:gameProcesses)any|=g.active&&!g.stopping;
    if(!any){Status(L"Chưa có game đang mở để đổi khu.");return;}
    gamesVisible=true;focusedGame=-1;autoGridGame=-1;Resize();
    areaTarget=target;if(++areaBatchToken==0)++areaBatchToken;
    areaBatchActive=true;areaBatchStarted=GetTickCount64();AreaControls();
    for(auto& g:gameProcesses)if(g.active&&!g.stopping){
        g.areaRequest=areaBatchToken;g.areaResult=bhl::AreaResult::Pending;
        if(!g.areaCapable)g.areaResult=bhl::AreaResult::Unsupported;
        else if(!g.child||!IsWindow(g.child)||!PostMessageW(g.child,AreaRequestMessage,areaBatchToken,target))g.areaResult=bhl::AreaResult::Closed;
        if(g.label)SetWindowTextW(g.label,(g.name+L" — "+bhl::AreaResultText(g.areaResult)).c_str());
    }
    SetTimer(window,3,250,nullptr);UpdateAreaBatch();
}
void CancelAreaBatch() {
    if(!areaBatchActive)return;
    for(auto& g:gameProcesses)if(g.areaRequest==areaBatchToken&&g.areaResult==bhl::AreaResult::Pending){
        if(g.child)PostMessageW(g.child,AreaCancelMessage,areaBatchToken,0);
        g.areaResult=bhl::AreaResult::Cancelled;
        if(g.label)SetWindowTextW(g.label,(g.name+L" — Đã hủy").c_str());
    }
    UpdateAreaBatch();
}
void AreaReply(HWND panel,unsigned token,bhl::AreaResult result) {
    if(!areaBatchActive||token!=areaBatchToken||result==bhl::AreaResult::Pending)return;
    for(auto& g:gameProcesses)if(g.panel==panel&&g.areaRequest==token&&g.areaResult==bhl::AreaResult::Pending){
        g.areaResult=result;if(g.label)SetWindowTextW(g.label,(g.name+L" — "+bhl::AreaResultText(result)).c_str());
        UpdateAreaBatch();return;
    }
}
void SendAreaReply(unsigned token,bhl::AreaResult result) {
    if(hostWindow&&IsWindow(hostWindow))PostMessageW(GetAncestor(hostWindow,GA_ROOT),AreaReplyMessage,
        reinterpret_cast<WPARAM>(hostWindow),static_cast<LPARAM>((static_cast<UINT_PTR>(token)<<16)|static_cast<unsigned>(result)));
}
void FinishArea(bhl::AreaResult result,const std::wstring& reason={}) {
    if(!areaActive)return;
    if(result==bhl::AreaResult::Timeout&&areaSent)result=bhl::AreaResult::SentUnconfirmed;
    areaActive=false;areaCapturePending=false;KillTimer(window,6);
    if(controller&&areaOcrZoomSaved){
        double restored=0;
        areaOcrZoomRestored=SUCCEEDED(controller->put_ZoomFactor(areaOcrOriginalZoom))&&
            SUCCEEDED(controller->get_ZoomFactor(&restored))&&std::abs(restored-areaOcrOriginalZoom)<.0001;
        areaOcrZoomSaved=false;
    }
    if(requestPanel){EnableWindow(areaInput,TRUE);EnableWindow(areaApply,TRUE);EnableWindow(areaCancel,FALSE);}
    if(!areaReport.empty()){
        auto escaped=bhl::JsString(reason.empty()?bhl::AreaResultText(result):reason);std::string ascii;for(auto c:escaped)ascii+=static_cast<char>(c);
        std::string method;for(auto c:areaOcrMethod)method+=static_cast<char>(c);
        std::ofstream out(areaReport,std::ios::binary);out<<"{\"version\":\"1.11.2\",\"targetArea\":"<<areaTarget
            <<",\"directRequest\":true,\"requestSent\":"<<(areaSent?"true":"false")<<",\"confirmed\":"<<((result==bhl::AreaResult::Success||result==bhl::AreaResult::Already)?"true":"false")
            <<",\"result\":"<<static_cast<unsigned>(result)<<",\"hudArea\":"<<areaLastHud<<",\"stableReadbacks\":"<<areaReadback.stableTarget
            <<",\"sourceArea\":"<<areaReadback.sourceArea
            <<",\"zoomBefore\":"<<areaOcrOriginalZoom<<",\"zoomRestored\":"<<(areaOcrZoomRestored?"true":"false")
            <<",\"ocrMethod\":\""<<method<<"\",\"message\":"<<ascii<<"}\n";
    }
    Status(L"Khu "+std::to_wstring(areaTarget)+L": "+(reason.empty()?bhl::AreaResultText(result):reason));
    SendAreaReply(areaToken,result);Resize();
}
void BeginArea(unsigned token,unsigned target) {
    if(!token||!target||target>bhl::MaxArea||(!hostWindow&&!requestPanel))return;
    if(areaFuture.valid()&&areaFuture.wait_for(std::chrono::milliseconds(0))==std::future_status::ready)areaFuture.get();
    if(areaActive||busy||areaFuture.valid()||!web){SendAreaReply(token,bhl::AreaResult::Busy);return;}
    areaToken=token;areaTarget=target;areaStage=0;areaReadback={};areaStarted=GetTickCount64();areaActive=true;areaSent=false;
    areaLastHud=0;areaOcrMethod.clear();areaOcrZoomRestored=true;
    if(web)web->ExecuteScript(L"globalThis.BhlEco?.interact();",nullptr);
    // Enlarge browser-rendered HUD text before capture, rather than upscaling a blurred PNG.
    // Restore the user's zoom on every FinishArea path, including cancellation and errors.
    // The synthetic 50-cell fixture has a fixed CSS layout; it does not use Unity's renderer.
    if(!areaFixture&&controller&&SUCCEEDED(controller->get_ZoomFactor(&areaOcrOriginalZoom))){
        areaOcrZoomSaved=SUCCEEDED(controller->put_ZoomFactor(bhl::AreaOcrConfig::CaptureZoom));
        areaOcrZoomRestored=!areaOcrZoomSaved;
    }
    if(areaFixture)web->ExecuteScript(L"window.fixtureClock+=60001",nullptr);
    if(requestPanel){EnableWindow(areaInput,FALSE);EnableWindow(areaApply,FALSE);EnableWindow(areaCancel,TRUE);}
    Status(L"Đang kiểm tra khu "+std::to_wstring(target)+L"…");
    Resize();SetTimer(window,6,250,nullptr);
}
std::wstring AreaViewScript() {
    if(areaFixture)return L"'READY|'+innerWidth+'|'+innerHeight";
    return FillSource(103)+L"\n"+FillSource(104)+L"\nbhlAreaView(BhlBuilds.documentBuild(document));";
}
void CheckAreaView(unsigned token,std::function<void(long,long)> action) {
    HRESULT hr=web->ExecuteScript(AreaViewScript().c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
        [this,token,action=std::move(action)](HRESULT error,LPCWSTR raw)->HRESULT{
            if(closing||!areaActive||token!=areaToken)return S_OK;
            if(FAILED(error)||!raw){FinishArea(bhl::AreaResult::BrowserError);return S_OK;}
            auto state=bhl::JsonStringValue(raw);
            if(state==L"UNVERIFIED_AREA_BUILD"){FinishArea(bhl::AreaResult::WrongBuild,L"Build mới chưa xác minh request đổi khu; dùng bảng khu trong game.");return S_OK;}
            if(state==L"WRONG_BUILD"){FinishArea(bhl::AreaResult::WrongBuild);return S_OK;}
            if(!state.starts_with(L"READY|")){FinishArea(bhl::AreaResult::NotWorld);return S_OK;}
            auto sep=state.find(L'|',6);if(sep==state.npos){FinishArea(bhl::AreaResult::BrowserError);return S_OK;}
            long width=wcstol(state.c_str()+6,nullptr,10),height=wcstol(state.c_str()+sep+1,nullptr,10);
            if(width<=0||height<=0||width>16384||height>16384){FinishArea(bhl::AreaResult::BrowserError);return S_OK;}
            action(width,height);return S_OK;
        }).Get());
    if(FAILED(hr))FinishArea(bhl::AreaResult::BrowserError);
}
void CaptureArea() {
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
                if(areaFixture||!areaReport.empty()){
                    auto path=areaFixture?folder/(startupLoginCard+L"-area-stage-"+std::to_wstring(areaStage)+L".png"):areaReport;
                    if(!areaFixture)path.replace_extension(L".stage-"+std::to_wstring(areaStage)+L".png");
                    std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(png.data()),static_cast<std::streamsize>(png.size()));}
                auto target=areaTarget;areaFutureToken=token;
                auto viewWidth=areaWidth;
                areaFuture=std::async(std::launch::async,[png=std::move(png),target,viewWidth]()mutable{return bhl::ReadAreaScreen(std::move(png),target,viewWidth);});return S_OK;
            }).Get());
        if(FAILED(hr))FinishArea(bhl::AreaResult::BrowserError);
    });
}
void SendDirectArea() {
    auto token=areaToken;areaCapturePending=true;
    auto script=std::wstring(L"(() => {try{return globalThis.BhlAreaTransport?BhlAreaTransport.change(")+std::to_wstring(areaTarget)+L",BhlBuilds.documentBuild(document)):'NO_SOCKET';}catch{return 'SEND_FAILED';}})()";
    HRESULT hr=web->ExecuteScript(script.c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this,token](HRESULT error,LPCWSTR raw)->HRESULT{
        if(closing||!areaActive||areaToken!=token)return S_OK;
        areaCapturePending=false;auto result=raw?bhl::JsonStringValue(raw):L"";
        if(FAILED(error)||result.empty())FinishArea(bhl::AreaResult::BrowserError);
        else if(result==L"SENT"){areaSent=true;areaStage=2;areaReadback.stableTarget=0;Status(L"Đã gửi request Khu "+std::to_wstring(areaTarget)+L". Đang xác nhận khu đến…");}
        else if(result==L"COOLDOWN")FinishArea(bhl::AreaResult::Cooldown);
        else if(result==L"WRONG_BUILD")FinishArea(bhl::AreaResult::WrongBuild);
        else if(result==L"NOT_WORLD"||result==L"HIDDEN")FinishArea(bhl::AreaResult::NotWorld);
        else FinishArea(bhl::AreaResult::TransportUnavailable);
        return S_OK;
    }).Get());if(FAILED(hr))FinishArea(bhl::AreaResult::BrowserError);
}
void PollArea() {
    if(!areaActive||closing)return;
    if(GetTickCount64()-areaStarted>30000){FinishArea(bhl::AreaResult::Timeout);return;}
    if(areaFuture.valid()){
        if(areaFuture.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return;
        auto screen=areaFuture.get();if(areaFutureToken!=areaToken)return;
        if(!screen.error.empty()){FinishArea(bhl::AreaResult::BrowserError,screen.error);return;}
        if(!screen.blocker.empty()){FinishArea(bhl::AreaResult::Blocked,screen.blocker);return;}
        if(screen.hud){areaLastHud=screen.current;areaOcrMethod=screen.hudMethod;}
        switch(areaReadback.Observe(areaTarget,areaSent,screen)){
        case bhl::AreaHudAction::Already:FinishArea(bhl::AreaResult::Already);return;
        case bhl::AreaHudAction::Confirmed:FinishArea(bhl::AreaResult::Success);return;
        case bhl::AreaHudAction::Send:SendDirectArea();return;
        case bhl::AreaHudAction::Wait:break;
        }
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
<script>window.fixtureTicks=0;window.fixtureArea=15;window.fixtureBlocked=false;
setInterval(()=>++window.fixtureTicks,100);
function toggle(){let grid=document.querySelector('#grid');grid.style.display=grid.style.display==='grid'?'none':'grid';
document.querySelector('#foot').style.display=grid.style.display==='grid'?'block':'none';
document.querySelector('#reason').textContent=grid.style.display==='grid'&&fixtureBlocked?'Vừa giao chiến: thoát chiến 5 giây rồi mới đổi khu.':''}
for(let n=1;n<=50;n++){let b=document.createElement('button');b.textContent=n;b.onclick=()=>{
if(fixtureBlocked)return;setTimeout(()=>{fixtureArea=n;document.querySelector('#label').textContent='Khu '+n;document.querySelector('#grid').style.display='none';document.querySelector('#foot').style.display='none'},200)};
document.querySelector('#grid').append(b)}</script>)HTML";
    page+=L"<script>"+FillSource(103)+FillSource(105)+LR"JS(
window.fixtureClock=100000;window.fixtureRequests=0;
class FixtureSocket {
 constructor(){this.url='wss://bathoangluc.online/ws';this.readyState=1}
 send(packet){const b=Array.from(packet);if(b[0]===15)return;
 if(b.length!==6||b.slice(0,5).join(',')!=='21,192,2,2,2')throw Error('Wrong measured packet');
 if(fixtureBlocked)return;
 ++fixtureRequests;const target=b[5]/2+1;
 setTimeout(()=>{fixtureArea=target;document.querySelector('#label').textContent='Khu '+target;document.querySelector('#grid').style.display='none';document.querySelector('#foot').style.display='none'},200);
 }
}
globalThis.BhlAreaTransport=createBhlAreaTransport(FixtureSocket,()=> 'READY|1024|640',{clock:()=>fixtureClock});
const socket=new FixtureSocket();socket.send(new Uint8Array([15,0]));
)JS"+L"</script>";
    web->NavigateToString(page.c_str());SetTimer(window,4,250,nullptr);
}
void WriteAreaSmoke(bool passed) {
    std::ofstream out(areaSmokeReport,std::ios::binary);
    out<<"{\"version\":\"1.11.2\",\"passed\":"<<(passed?"true":"false")
        <<",\"localFixtureOnly\":true,\"directRequestAndHudReadback\":"<<(areaSmokeStage>=2?"true":"false")
        <<",\"alreadyAtTargetVerified\":"<<(areaSmokeStage>=3?"true":"false")
        <<",\"mixedResultsVerified\":"<<(areaSmokeStage>=4?"true":"false")
        <<",\"cancellationVerified\":"<<(passed?"true":"false")<<",\"areas\":[";
    for(size_t i=0;i<gameProcesses.size();++i){if(i)out<<',';out<<gameProcesses[i].fixtureArea;}
    out<<"],\"requestCounts\":[";for(size_t i=0;i<gameProcesses.size();++i){if(i)out<<',';out<<gameProcesses[i].fixtureRequests;}out<<"]}\n";out.close();PostMessageW(window,WM_CLOSE,0,0);
}
void PollAreaSmoke() {
    if(GetTickCount64()-hostSmokeStarted>65000){WriteAreaSmoke(false);return;}
    if(gameProcesses.size()!=2)return;
    auto&a=gameProcesses[0];auto&b=gameProcesses[1];
    if(areaSmokeStage==0&&a.child&&b.child&&a.areaCapable&&b.areaCapable&&a.ticks>2&&b.ticks>2){
        SetWindowTextW(areaInput,L"22");BeginAreaBatch();areaSmokeStage=1;
    }else if(areaSmokeStage==1&&!areaBatchActive){
        if(a.areaResult!=bhl::AreaResult::Success||b.areaResult!=bhl::AreaResult::Success){WriteAreaSmoke(false);return;}
        if(a.fixtureArea!=22||b.fixtureArea!=22)return;
        SetWindowTextW(areaInput,L"22");BeginAreaBatch();areaSmokeStage=2;
    }else if(areaSmokeStage==2&&!areaBatchActive){
        if(a.areaResult!=bhl::AreaResult::Already||b.areaResult!=bhl::AreaResult::Already){WriteAreaSmoke(false);return;}
        PostMessageW(b.child,FixtureBlockMessage,0,1);SetWindowTextW(areaInput,L"23");BeginAreaBatch();areaSmokeStage=3;
    }else if(areaSmokeStage==3&&!areaBatchActive){
        if(a.areaResult!=bhl::AreaResult::Success||b.areaResult!=bhl::AreaResult::Blocked){WriteAreaSmoke(false);return;}
        if(a.fixtureArea!=23||b.fixtureArea!=22)return;
        SetWindowTextW(areaInput,L"24");BeginAreaBatch();CancelAreaBatch();areaSmokeCancelledAt=GetTickCount64();areaSmokeStage=4;
    }else if(areaSmokeStage==4&&GetTickCount64()-areaSmokeCancelledAt>1500){
        WriteAreaSmoke(!areaBatchActive&&a.fixtureArea==23&&b.fixtureArea==22&&a.areaResult==bhl::AreaResult::Cancelled&&b.areaResult==bhl::AreaResult::Cancelled&&a.fixtureRequests==2&&b.fixtureRequests==1);
    }
}
