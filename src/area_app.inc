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
    Status(L"Khu "+std::to_wstring(areaTarget)+L": đã chuyển cho game "+std::to_wstring(selectedCount)+L"/"+std::to_wstring(total)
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
    areaCallPending=false;
    if(!areaReport.empty()){
        auto escaped=bhl::JsString(reason.empty()?bhl::AreaResultText(result):reason);std::string ascii;for(auto c:escaped)ascii+=static_cast<char>(c);
        std::ofstream out(areaReport,std::ios::binary);
        out<<"{\"version\":\"1.11.22\",\"targetArea\":"<<areaTarget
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
    areaToken=token;areaTarget=target;areaActive=true;
    areaStarted=GetTickCount64();areaFirstCall=true;areaCallPending=false;
    SetTimer(window,6,200,nullptr);PollArea();
}
void PollArea() {
    if(closing)return;
    if(!areaActive){KillTimer(window,6);DispatchPanelTarget();return;}
    if(GetTickCount64()-areaStarted>8000){FinishArea(bhl::AreaResult::SelectedTimeout);return;}
    if(areaCallPending)return;
    auto token=areaToken;
    auto script=L"globalThis.bhlSelectArea?.("+std::to_wstring(areaTarget)+L","+std::to_wstring(token)
        +L","+(areaFirstCall?L"true":L"false")+L")";
    areaCallPending=true;areaFirstCall=false;
    auto hr=web->ExecuteScript(script.c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
        [this,token](HRESULT error,LPCWSTR raw)->HRESULT{
            if(closing||!areaActive||areaToken!=token)return S_OK;
            areaCallPending=false;
            auto state=(!FAILED(error)&&raw)?bhl::JsonStringValue(raw):L"";
            if(state==L"LOADING")return S_OK;
            if(state==L"HANDLED")FinishArea(bhl::AreaResult::Selected);
            else if(state==L"BLOCKED")FinishArea(bhl::AreaResult::Blocked);
            else if(state==L"BUSY")FinishArea(bhl::AreaResult::Busy);
            else if(state==L"MISSING")FinishArea(bhl::AreaResult::AreaMissing);
            else if(state==L"UNAVAILABLE")FinishArea(bhl::AreaResult::PickerUnavailable);
            else if(state==L"NOT_WORLD")FinishArea(bhl::AreaResult::NotWorld);
            else if(state==L"INCOMPATIBLE")FinishArea(bhl::AreaResult::PickerIncompatible);
            else FinishArea(bhl::AreaResult::BrowserError);
            return S_OK;
        }).Get());
    if(FAILED(hr))FinishArea(bhl::AreaResult::BrowserError);
}
void StartAreaFixture() {
    // Run the production selection bridge in both WebViews against a local game model.
    auto page=L"<!doctype html><title>Local game picker fixture</title><script>"+FillSource(104)
        +L"\n"+FillSource(119)+L"\n"+FillSource(117)+L"\nglobalThis.fixtureScout="+(startupLoginCard==L"fixture_one"?L"true":L"false")+L";\n"+FillSource(113)+L"</script>";
    web->NavigateToString(page.c_str());
    SetTimer(window,4,250,nullptr);
}
void WriteAreaSmoke(bool passed) {
    std::ofstream out(areaSmokeReport,std::ios::binary);
    out<<"{\"version\":\"1.11.22\",\"passed\":"<<(passed?"true":"false")
        <<",\"stage\":"<<areaSmokeStage<<",\"bossPathArrivedInSixCards\":"<<(passed?"true":"false")<<",\"localFixtureOnly\":true,\"bossDispatchToLastReplyMs\":"<<smokeLastResponseMs<<",\"bossReplies\":"<<smokeBossReplies<<",\"areas\":[";
    for(size_t i=0;i<std::min<size_t>(2,gameProcesses.size());++i){if(i)out<<',';out<<gameProcesses[i].fixtureArea;}
    out<<"],\"selectionCounts\":[";for(size_t i=0;i<std::min<size_t>(2,gameProcesses.size());++i){if(i)out<<',';out<<gameProcesses[i].fixtureRequests;}out<<"]}\n";out.close();PostMessageW(window,WM_CLOSE,0,0);
}
void PollAreaSmoke() {
    if(GetTickCount64()-hostSmokeStarted>65000){WriteAreaSmoke(false);return;}
    if(gameProcesses.size()<2)return;
    auto&a=gameProcesses[0];auto&b=gameProcesses[1];
    if(areaSmokeStage==0&&a.child&&b.child&&a.areaCapable&&b.areaCapable&&a.ticks>2&&b.ticks>2){
        focusedGame=0;Resize(); // The other fixture remains a background card.
        SetWindowTextW(areaInput,L"22");BeginAreaBatch();
        SetWindowTextW(areaInput,L"23");BeginAreaBatch();areaSmokeStage=1;
    }else if(areaSmokeStage==1&&!areaBatchActive&&areaBatches.empty()){
        if(a.areaResult!=bhl::AreaResult::Selected||b.areaResult!=bhl::AreaResult::Selected){WriteAreaSmoke(false);return;}
        if(a.fixtureRequests<2||b.fixtureRequests<2)return;
        if(a.fixtureRequests!=2||b.fixtureRequests!=2||a.fixtureArea!=22||b.fixtureArea!=22){WriteAreaSmoke(false);return;}
        SetWindowTextW(mapInput,L"vong nguyet truc ho");SetWindowTextW(areaInput,L"2");
        SendMessageW(window,WM_COMMAND,TravelApply,reinterpret_cast<LPARAM>(travelButton));
        SendMessageW(mapSelect,CB_SETCURSEL,1,0);PickSavedMap();SetWindowTextW(areaInput,L"1");
        SendMessageW(window,WM_COMMAND,TravelApply,reinterpret_cast<LPARAM>(travelButton));areaSmokeStage=2;
    }else if(areaSmokeStage==2&&!travelWaiting){
        if(a.travelResult!=bhl::AreaResult::Sent||b.travelResult!=bhl::AreaResult::Sent||a.resolvedMap!=0||b.resolvedMap!=0){WriteAreaSmoke(false);return;}
        SetWindowTextW(mapInput,L"vong nguyet truc ho");BeginMapLookup(false);areaSmokeStage=3;
    }else if(areaSmokeStage==3&&!lookupPanel){
        if(savedMaps.size()!=5||savedMaps.back().id!=39||savedMaps.back().name!=L"Vọng Nguyệt Trúc Hồ"){WriteAreaSmoke(false);return;}
        BeginMapLookup(false);areaSmokeStage=4;
    }else if(areaSmokeStage==4&&!lookupPanel){
        if(savedMaps.size()!=5){WriteAreaSmoke(false);return;}
        SetWindowTextW(mapInput,L"kinh cuc lam");BeginMapLookup(true);areaSmokeStage=5;
    }else if(areaSmokeStage==5&&!lookupPanel){
        std::vector<SavedMap> disk;
        if(!ReadMapList(disk)||disk.size()!=5||disk.back().id!=1||disk.back().name!=L"Kinh Cức Lâm"){WriteAreaSmoke(false);return;}
        while(!savedMaps.empty()){
            const auto before=savedMaps.size();DeleteSavedMap();
            if(savedMaps.size()+1!=before){WriteAreaSmoke(false);return;}
        }
        disk.clear();
        if(!ReadMapList(disk)||!disk.empty()||bossEnabled){WriteAreaSmoke(false);return;}
        for(auto card:{L"fixture_three",L"fixture_four",L"fixture_five",L"fixture_six"}){
            accounts.push_back({card,L"",L"LocalFixture_123!"});
            selected=static_cast<int>(accounts.size())-1;StartGame();
        }
        areaSmokeStage=6;
    }else if(areaSmokeStage==6&&gameProcesses.size()==6&&
             std::all_of(gameProcesses.begin(),gameProcesses.end(),[](auto& g){return g.child&&g.bossCapable&&g.ticks>2;})){
        SendMessageW(bossToggle,BM_CLICK,0,0);areaSmokeStage=7;
    }else if(areaSmokeStage==7&&std::all_of(gameProcesses.begin(),gameProcesses.end(),[](auto& g){
        return g.bossLabel.find(L"đang ở đây")!=std::wstring::npos;
    })){
        SendMessageW(bossToggle,BM_CLICK,0,0);
        const auto mapIndex=SendMessageW(bossMapSelect,CB_FINDSTRINGEXACT,static_cast<WPARAM>(-1),reinterpret_cast<LPARAM>(L"Thạch Xà Lĩnh"));
        if(mapIndex==CB_ERR){WriteAreaSmoke(false);return;}
        SendMessageW(bossMapSelect,CB_SETCURSEL,mapIndex,0);SelectBossMap();
        const auto index=SendMessageW(bossNameSelect,CB_FINDSTRINGEXACT,static_cast<WPARAM>(-1),reinterpret_cast<LPARAM>(L"Thạch Giáp Thú Vương"));
        if(index==CB_ERR||SendMessageW(bossNameSelect,CB_GETITEMDATA,index,0)!=964){WriteAreaSmoke(false);return;}
        SendMessageW(bossNameSelect,CB_SETCURSEL,index,0);SelectBossName();
        SendMessageW(bossToggle,BM_CLICK,0,0);areaSmokeStage=8;
    }else if(areaSmokeStage==8&&std::all_of(gameProcesses.begin(),gameProcesses.end(),[](auto& g){
        return g.bossLabel.find(L"đã gửi yêu cầu tìm Thạch Giáp Thú Vương")!=std::wstring::npos;
    })){
        SendMessageW(bossPathToggle,BM_CLICK,0,0);areaSmokeStage=9;
    }else if(areaSmokeStage==9&&std::all_of(gameProcesses.begin(),gameProcesses.end(),[](auto& g){
        return g.bossPathLabel==L" · đã tới ô boss";
    })){
        SendMessageW(bossPathToggle,BM_CLICK,0,0);
        SendMessageW(bossToggle,BM_CLICK,0,0);
        WriteAreaSmoke(!bossEnabled&&!bossPathEnabled&&smokeBossReplies==6&&std::all_of(gameProcesses.begin(),gameProcesses.end(),
            [](auto& g){return g.bossLabel.empty()&&g.bossPathLabel.empty();}));
    }
}
