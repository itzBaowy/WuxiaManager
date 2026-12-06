// App members: UI broadcast, per-browser state machine, and local integration fixture.
void AreaControls() {
    for(auto h:{areaApply,areaInput,accountsTab,gamesTab,gridButton,fresh})if(h)EnableWindow(h,!areaBatchActive);
    for(auto& g:gameProcesses)if(g.focusButton)EnableWindow(g.focusButton,!areaBatchActive);
}
void UpdateAreaBatch() {
    if(!areaBatchActive)return;
    unsigned total=0,done=0,sent=0;
    for(auto& g:gameProcesses)if(g.areaRequest==areaBatchToken){
        ++total;
        if(g.areaResult==bhl::AreaResult::Pending&&GetTickCount64()-areaBatchStarted>35000){
            g.areaResult=bhl::AreaResult::Timeout;
            RefreshGameLabel(g);
        }
        if(g.areaResult!=bhl::AreaResult::Pending)++done;
        if(g.areaResult==bhl::AreaResult::Sent)++sent;
    }
    Status(L"Khu "+std::to_wstring(areaTarget)+L": đã gửi "+std::to_wstring(sent)+L"/"+std::to_wstring(total)
        +L" · kết quả khác "+std::to_wstring(done-sent)+L" · đang chờ "+std::to_wstring(total-done));
    if(done==total){areaBatchActive=false;AreaControls();}
}
void BeginAreaBatch() {
    if(areaBatchActive)return;
    auto target=bhl::ParseArea(Text(areaInput));
    if(!target){Status(L"Nhập số khu từ 1 đến 50 theo bảng khu của build hiện tại.");return;}
    bool any=false;for(const auto& g:gameProcesses)any|=g.active&&!g.stopping;
    if(!any){Status(L"Chưa có game đang mở để đổi khu.");return;}
    areaTarget=target;areaBatchToken=areaBatchToken%65535+1;
    areaBatchActive=true;areaBatchStarted=GetTickCount64();AreaControls();
    for(auto& g:gameProcesses)if(g.active&&!g.stopping){
        g.areaRequest=areaBatchToken;g.areaResult=bhl::AreaResult::Pending;
        if(!g.areaCapable)g.areaResult=bhl::AreaResult::Unsupported;
        else if(!g.child||!IsWindow(g.child)||!PostMessageW(g.child,AreaRequestMessage,areaBatchToken,target))g.areaResult=bhl::AreaResult::Closed;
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
    if(requestPanel){EnableWindow(areaInput,TRUE);EnableWindow(areaApply,TRUE);}
    if(!areaReport.empty()){
        auto escaped=bhl::JsString(reason.empty()?bhl::AreaResultText(result):reason);std::string ascii;for(auto c:escaped)ascii+=static_cast<char>(c);
        std::ofstream out(areaReport,std::ios::binary);
        out<<"{\"version\":\"1.11.7\",\"targetArea\":"<<areaTarget
           <<",\"directRequest\":true,\"requestSent\":"<<(result==bhl::AreaResult::Sent?"true":"false")
           <<",\"confirmed\":false,\"result\":"<<static_cast<unsigned>(result)<<",\"message\":"<<ascii<<"}\n";
    }
    Status(L"Khu "+std::to_wstring(areaTarget)+L": "+(reason.empty()?bhl::AreaResultText(result):reason));
    SendAreaReply(areaToken,result);
}
void BeginArea(unsigned token,unsigned target) {
    if(!token||!target||target>bhl::MaxArea||(!hostWindow&&!requestPanel))return;
    if(areaActive||busy||!web){SendAreaReply(token,bhl::AreaResult::Busy);return;}
    areaToken=token;areaTarget=target;areaActive=true;
    if(requestPanel){EnableWindow(areaInput,FALSE);EnableWindow(areaApply,FALSE);}
    SetTimer(window,6,10000,nullptr);
    SendDirectArea();
}
void SendDirectArea() {
    auto token=areaToken;
    auto script=std::wstring(L"(() => {try{return globalThis.BhlAreaTransport?BhlAreaTransport.change(")+std::to_wstring(areaTarget)+L"):'NO_SOCKET';}catch{return 'SEND_FAILED';}})()";
    HRESULT hr=web->ExecuteScript(script.c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this,token](HRESULT error,LPCWSTR raw)->HRESULT{
        if(closing||!areaActive||areaToken!=token)return S_OK;
        auto result=raw?bhl::JsonStringValue(raw):L"";
        if(FAILED(error)||result.empty())FinishArea(bhl::AreaResult::BrowserError);
        else if(result==L"SENT")FinishArea(bhl::AreaResult::Sent);
        else if(result==L"SEND_FAILED")FinishArea(bhl::AreaResult::SendFailed);
        else if(result==L"COOLDOWN")FinishArea(bhl::AreaResult::Cooldown);
        else if(result==L"NOT_WORLD"||result==L"HIDDEN")FinishArea(bhl::AreaResult::NotWorld);
        else FinishArea(bhl::AreaResult::TransportUnavailable);
        return S_OK;
    }).Get());if(FAILED(hr))FinishArea(bhl::AreaResult::BrowserError);
}
void StartAreaFixture() {
    std::wstring page=L"<html><body>Local socket fixture<script>"+FillSource(105)+LR"JS(
window.fixtureTicks=0;window.fixtureRequests=0;window.fixtureArea=15;window.fixtureClock=100000;
setInterval(()=>++fixtureTicks,100);
class FixtureSocket {
 constructor(){this.url='wss://bathoangluc.online/ws';this.readyState=1;}
 send(packet){
   if(packet[0]===15)return;
   if(packet.length!==6||packet.slice(0,5).join(',')!=='21,192,2,2,2')throw Error('Unexpected packet');
   ++fixtureRequests;
   // Leave the simulated character in its original area. Sending needs no arrival event.
 }
}
globalThis.BhlAreaTransport=createBhlAreaTransport(FixtureSocket,()=> 'READY',{clock:()=>fixtureClock});
const socket=new FixtureSocket();socket.send(new Uint8Array([15,0]));
)JS"+L"</script></body></html>";
    web->NavigateToString(page.c_str());SetTimer(window,4,250,nullptr);
}
void WriteAreaSmoke(bool passed) {
    std::ofstream out(areaSmokeReport,std::ios::binary);
    out<<"{\"version\":\"1.11.7\",\"passed\":"<<(passed?"true":"false")
        <<",\"localFixtureOnly\":true,\"areas\":[";
    for(size_t i=0;i<gameProcesses.size();++i){if(i)out<<',';out<<gameProcesses[i].fixtureArea;}
    out<<"],\"requestCounts\":[";for(size_t i=0;i<gameProcesses.size();++i){if(i)out<<',';out<<gameProcesses[i].fixtureRequests;}out<<"]}\n";out.close();PostMessageW(window,WM_CLOSE,0,0);
}
void PollAreaSmoke() {
    if(GetTickCount64()-hostSmokeStarted>65000){WriteAreaSmoke(false);return;}
    if(gameProcesses.size()!=2)return;
    auto&a=gameProcesses[0];auto&b=gameProcesses[1];
    if(areaSmokeStage==0&&a.child&&b.child&&a.areaCapable&&b.areaCapable&&a.ticks>2&&b.ticks>2){
        SetWindowTextW(areaInput,L"15");BeginAreaBatch();areaSmokeStage=1;
    }else if(areaSmokeStage==1&&!areaBatchActive){
        if(a.areaResult!=bhl::AreaResult::Sent||b.areaResult!=bhl::AreaResult::Sent){WriteAreaSmoke(false);return;}
        if(a.fixtureRequests!=1||b.fixtureRequests!=1)return;
        SetWindowTextW(areaInput,L"23");BeginAreaBatch();areaSmokeStage=2;
    }else if(areaSmokeStage==2&&!areaBatchActive){
        WriteAreaSmoke(a.areaResult==bhl::AreaResult::Cooldown&&b.areaResult==bhl::AreaResult::Cooldown&&
            a.fixtureRequests==1&&b.fixtureRequests==1&&a.fixtureArea==15&&b.fixtureArea==15);
    }
}
