struct Destination { int id; const wchar_t* name; };
static constexpr Destination destinations[] = {
    {14,L"Vong Hồn Cổ Thành"}, {0,L"Thanh Khê Thôn"}, {2,L"Liệt Dương Sa Mạc"},
    {15,L"Thạch Xà Lĩnh"}
};

struct TravelNameCommand {
    WORD token, area;
    wchar_t name[129];
};
static constexpr ULONG_PTR TravelNameTag=0x42484c54;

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
    int mapId=-1;bool differentIds=false;
    for(const auto& g:gameProcesses) if(g.travelToken==travelToken&&g.resolvedMap>=0) {
        if(mapId>=0&&mapId!=g.resolvedMap)differentIds=true;
        mapId=g.resolvedMap;
    }
    auto text=travelName;
    if(mapId>=0&&!differentIds) text+=L" (ID "+std::to_wstring(mapId)+L")";
    text+=L" · Khu "+std::to_wstring(travelArea)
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
    const auto mapName=Text(mapInput);
    const auto area=bhl::ParseArea(Text(areaInput));
    if (mapName.size()>128||mapName.find_first_not_of(L" \t\r\n")==std::wstring::npos||!area) {
        Status(L"Chọn hoặc nhập tên bản đồ và nhập khu từ 1 đến 50.");return;
    }
    travelName=mapName;travelArea=area;
    travelToken=travelToken%65535+1;travelStarted=GetTickCount64();
    lastTravelStatus.clear();travelWaiting=false;
    TravelNameCommand command{static_cast<WORD>(travelToken),static_cast<WORD>(area),{}};
    mapName.copy(command.name,mapName.size());
    COPYDATASTRUCT packet{TravelNameTag,sizeof(command),&command};
    const auto preset=std::find_if(std::begin(destinations),std::end(destinations),[&](const auto& d){return mapName==d.name;});
    for (auto& g:gameProcesses) {
        if(!g.active||g.stopping) {g.travelToken=0;continue;}
        travelWaiting=true;g.travelToken=travelToken;g.resolvedMap=-1;g.travelResult=bhl::AreaResult::Pending;
        if (!g.travelCapable) g.travelResult=bhl::AreaResult::Unsupported;
        else if (!IsWindow(g.child)) g.travelResult=bhl::AreaResult::Closed;
        else if (g.travelNames) {
            DWORD_PTR accepted=0;
            if(!SendMessageTimeoutW(g.child,WM_COPYDATA,reinterpret_cast<WPARAM>(window),reinterpret_cast<LPARAM>(&packet),
                SMTO_ABORTIFHUNG|SMTO_BLOCK,500,&accepted)||!accepted) g.travelResult=bhl::AreaResult::SendFailed;
        } else if(preset==std::end(destinations)) g.travelResult=bhl::AreaResult::Unsupported;
        else {
            const auto index=static_cast<unsigned>(preset-std::begin(destinations));
            if(!PostMessageW(g.child,TravelRequestMessage,reinterpret_cast<WPARAM>(window),MAKELPARAM(MAKEWORD(area,index),travelToken)))
                g.travelResult=bhl::AreaResult::Closed;
        }
    }
    if (travelWaiting) UpdateTravelStatus();
    else Status(L"Chưa có game đang mở để truyền tống.");
}

void TravelInGame(LPARAM payload) {
    const unsigned index=HIBYTE(LOWORD(payload)),area=LOBYTE(LOWORD(payload)),token=HIWORD(payload);
    if (!token||index>=std::size(destinations)||!area||area>bhl::MaxArea) return;
    const auto& dest=destinations[index];
    auto script=L"globalThis.bhlMapTravel?.("+std::to_wstring(dest.id)+L","+bhl::JsString(dest.name)+L","+std::to_wstring(area)+L")";
    ExecuteTravel(token,script);
}

BOOL ReceiveTravelName(const COPYDATASTRUCT* packet) {
    if(!packet||packet->cbData!=sizeof(TravelNameCommand)||!packet->lpData)return FALSE;
    const auto& cmd=*static_cast<const TravelNameCommand*>(packet->lpData);
    if(packet->dwData==MapLookupTag)return ReadMapName(cmd);
    if(packet->dwData!=TravelNameTag)return FALSE;
    if(!cmd.token||!cmd.area||cmd.area>bhl::MaxArea||!cmd.name[0]||cmd.name[128]!=L'\0')return FALSE;
    auto script=L"globalThis.bhlMapTravelByName?.("+bhl::JsString(cmd.name)+L","+std::to_wstring(cmd.area)+L")";
    ExecuteTravel(cmd.token,script);
    return TRUE;
}

void ExecuteTravel(unsigned token,const std::wstring& script) {
    auto reply=[this,token](bhl::AreaResult result,unsigned encodedId=0) {
        if (!closing&&IsWindow(hostWindow)) PostMessageW(GetAncestor(hostWindow,GA_ROOT),TravelReplyMessage,
            reinterpret_cast<WPARAM>(hostWindow),static_cast<LPARAM>((static_cast<UINT_PTR>(encodedId)<<32)|static_cast<DWORD>(MAKELPARAM(static_cast<unsigned>(result),token))));
    };
    if (!web||busy||closing) { reply(bhl::AreaResult::Busy);return; }
    auto hr=web->ExecuteScript(script.c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
        [reply](HRESULT error,LPCWSTR raw)->HRESULT {
            auto value=SUCCEEDED(error)&&raw?bhl::JsonStringValue(raw):L"";
            if(value.starts_with(L"HANDLED|")) {
                wchar_t* end{};const auto id=wcstol(value.c_str()+8,&end,10);
                if(end==value.c_str()+8||*end||id<0||id>=INT_MAX) reply(bhl::AreaResult::BrowserError);
                else reply(bhl::AreaResult::Sent,static_cast<unsigned>(id)+1);
            } else if(value==L"MAP_UNKNOWN") reply(bhl::AreaResult::MapUnknown);
            else if(value==L"MAP_AMBIGUOUS") reply(bhl::AreaResult::MapAmbiguous);
            else if(value==L"HANDLED") reply(bhl::AreaResult::Sent);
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
        g.travelResult=static_cast<bhl::AreaResult>(LOWORD(payload));
        g.resolvedMap=static_cast<int>(static_cast<UINT_PTR>(payload)>>32)-1;
        UpdateTravelStatus();return;
    }
}
