struct Destination { int id; const wchar_t* name; };
static constexpr Destination destinations[] = {
    {14,L"Vong Hồn Cổ Thành"}, {0,L"Thanh Khê Thôn"}, {2,L"Liệt Dương Sa Mạc"},
    {15,L"Thạch Xà Lĩnh"}
};

void UpdateTravelStatus() {
    if (!travelWaiting) return;
    unsigned total=0, sent=0, pendingCount=0;
    for (auto& g:gameProcesses) {
        if (g.travelToken!=travelToken) continue;
        ++total;
        if (g.travelResult==bhl::AreaResult::Pending) {
            if (!g.active||g.stopping) g.travelResult=bhl::AreaResult::Closed;
            else if (GetTickCount64()-travelStarted>8000) g.travelResult=bhl::AreaResult::Timeout;
            else ++pendingCount;
        }
        if (g.travelResult==bhl::AreaResult::Sent) ++sent;
    }
    auto text=std::wstring(destinations[travelIndex].name)+L" · Khu "+std::to_wstring(travelArea)
        +L" · đã gửi "+std::to_wstring(sent)+L"/"+std::to_wstring(total);
    if (pendingCount) text+=L" · đang chờ "+std::to_wstring(pendingCount);
    if (total>sent+pendingCount) {
        for (const auto& g:gameProcesses) if (g.travelToken==travelToken &&
            g.travelResult!=bhl::AreaResult::Pending && g.travelResult!=bhl::AreaResult::Sent)
            text+=L" · "+g.name+L": "+bhl::AreaResultText(g.travelResult);
    }
    if (text!=lastTravelStatus) { Status(text);lastTravelStatus=std::move(text); }
    travelWaiting=pendingCount!=0;
}

void TravelAll() {
    const auto selectedMap=SendMessageW(mapSelect,CB_GETCURSEL,0,0);
    const auto area=bhl::ParseArea(Text(areaInput));
    if (selectedMap<0||static_cast<size_t>(selectedMap)>=std::size(destinations)||!area) {
        Status(L"Chọn bản đồ và nhập khu từ 1 đến 50.");return;
    }
    travelIndex=static_cast<unsigned>(selectedMap);travelArea=area;
    travelToken=travelToken%65535+1;travelStarted=GetTickCount64();
    lastTravelStatus.clear();travelWaiting=false;
    const auto payload=MAKELPARAM(MAKEWORD(area,travelIndex),travelToken);
    for (auto& g:gameProcesses) {
        if(!g.active||g.stopping) {g.travelToken=0;continue;}
        travelWaiting=true;g.travelToken=travelToken;g.travelResult=bhl::AreaResult::Pending;
        if (!g.travelCapable) g.travelResult=bhl::AreaResult::Unsupported;
        else if (!IsWindow(g.child)||!PostMessageW(g.child,TravelRequestMessage,reinterpret_cast<WPARAM>(window),payload))
            g.travelResult=bhl::AreaResult::Closed;
    }
    if (travelWaiting) UpdateTravelStatus();
    else Status(L"Chưa có game đang mở để truyền tống.");
}

void TravelInGame(LPARAM payload) {
    const unsigned index=HIBYTE(LOWORD(payload)),area=LOBYTE(LOWORD(payload)),token=HIWORD(payload);
    if (!token||index>=std::size(destinations)||!area||area>bhl::MaxArea) return;
    auto reply=[this,token](bhl::AreaResult result) {
        if (!closing&&IsWindow(hostWindow)) PostMessageW(GetAncestor(hostWindow,GA_ROOT),TravelReplyMessage,
            reinterpret_cast<WPARAM>(hostWindow),MAKELPARAM(static_cast<unsigned>(result),token));
    };
    if (!web||busy||closing) { reply(bhl::AreaResult::Busy);return; }
    const auto& dest=destinations[index];
    auto script=L"globalThis.bhlMapTravel?.("+std::to_wstring(dest.id)+L","+bhl::JsString(dest.name)+L","+std::to_wstring(area)+L")";
    auto hr=web->ExecuteScript(script.c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
        [reply](HRESULT error,LPCWSTR raw)->HRESULT {
            auto value=SUCCEEDED(error)&&raw?bhl::JsonStringValue(raw):L"";
            if(value==L"HANDLED") reply(bhl::AreaResult::Sent);
            else if(value==L"NOT_WORLD") reply(bhl::AreaResult::NotWorld);
            else if(value==L"BLOCKED") reply(bhl::AreaResult::Blocked);
            else if(value==L"INCOMPATIBLE") reply(bhl::AreaResult::Unsupported);
            else reply(bhl::AreaResult::BrowserError);
            return S_OK;
        }).Get());
    if (FAILED(hr)) reply(bhl::AreaResult::BrowserError);
}

void TravelReply(HWND panel,LPARAM payload) {
    if(!travelWaiting||HIWORD(payload)!=travelToken)return;
    for(auto& g:gameProcesses) if(g.panel==panel&&g.travelToken==travelToken&&g.travelResult==bhl::AreaResult::Pending){
        g.travelResult=static_cast<bhl::AreaResult>(LOWORD(payload));UpdateTravelStatus();return;
    }
}
