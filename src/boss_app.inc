HWND bossToggle{};
bool bossEnabled=false,bossPending=false;
unsigned bossGeneration=0;
enum class BossState : unsigned { Clear, World, Stale, Unsupported, Found, Sent, Here, Blocked, Busy };
void SyncBossMode(GameProcess& g){
    if(g.child&&g.bossCapable)PostMessageW(g.child,BossModeMessage,reinterpret_cast<WPARAM>(window),bossEnabled);
}
void ToggleBossWatch(){
    bossEnabled=SendMessageW(bossToggle,BM_GETCHECK,0,0)==BST_CHECKED;
    for(auto& g:gameProcesses)if(g.active&&!g.stopping){
        SyncBossMode(g);
        g.seenBossMap=-1;g.seenBossArea=0;
        g.bossLabel=bossEnabled?(g.bossCapable?L" · chờ bảng khu":L" · chờ phiên hỗ trợ boss"):L"";
        RefreshGameLabel(g);
    }
    if(!areaSmokeReport.empty())return;
    std::ofstream out(folder/L"boss-watch.txt");out<<(bossEnabled?1:0);out.close();
    Status(!out?L"Đã áp dụng nhưng chưa lưu được tùy chọn boss.":bossEnabled?
        L"Đang theo dõi khu có boss trên bản đồ của từng card.":L"Đã tắt tự vào khu boss.");
}
void SetChildBossMode(bool enabled){
    if(bossEnabled==enabled)return;
    ++bossGeneration;bossEnabled=enabled;bossPending=false;
    KillTimer(window,13);
    if(web)web->ExecuteScript(L"globalThis.BhlBossWatch?.reset()",nullptr);
    if(enabled)SetTimer(window,13,1500,nullptr);
}
void PollBossWatch(bool enter){
    if(!bossEnabled||bossPending||!web||closing||busy||areaActive)return;
    auto epoch=bossGeneration;
    bossPending=true;
    auto hr=web->ExecuteScript(enter?L"globalThis.BhlBossWatch?.enter()":L"globalThis.BhlBossWatch?.poll()",
        Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this,epoch,enter](HRESULT error,LPCWSTR raw)->HRESULT{
            if(epoch!=bossGeneration||closing)return S_OK;
            bossPending=false;
            const auto value=SUCCEEDED(error)&&raw?bhl::JsonStringValue(raw):L"UNSUPPORTED";
            if(value.empty()||!bossEnabled||!IsWindow(hostWindow))return S_OK;
            auto state=BossState::Unsupported;
            const auto sep=value.find(L'|');
            auto text=value.substr(0,sep);
            if(text==L"CLEAR")state=BossState::Clear;
            else if(text==L"WORLD")state=BossState::World;
            else if(text==L"STALE")state=BossState::Stale;
            else if(text==L"BLOCKED")state=BossState::Blocked;
            else if(text==L"BUSY")state=BossState::Busy;
            else if(text==L"FOUND")state=BossState::Found;
            else if(text==L"HERE")state=BossState::Here;
            else if(text==L"SENT")state=BossState::Sent;
            unsigned map=0,area=0;
            if(sep!=std::wstring::npos){
                wchar_t* end=nullptr;const auto* start=value.c_str()+sep+1;
                long id=wcstol(start,&end,10);
                if(end==start||*end!=L'|'||id<0||id==LONG_MAX)return S_OK;
                start=end+1;long shard=wcstol(start,&end,10);
                if(end==start||*end||shard<1||shard>50)return S_OK;
                map=static_cast<unsigned>(id);area=static_cast<unsigned>(shard);
            }
            const UINT_PTR packet=(static_cast<UINT_PTR>(map)<<32)|(area<<8)|static_cast<unsigned>(state);
            PostMessageW(GetAncestor(hostWindow,GA_ROOT),BossNoticeMessage,reinterpret_cast<WPARAM>(hostWindow),static_cast<LPARAM>(packet));
            if(!enter&&state==BossState::Found&&area)PollBossWatch(true);
            return S_OK;
        }).Get());
    if(FAILED(hr))bossPending=false;
}
void BossNotice(HWND panel,UINT_PTR packet){
    if(!bossEnabled||gameOnly)return;
    auto state=static_cast<BossState>(packet&255);
    const unsigned area=(packet>>8)&255;
    const int map=static_cast<int>(packet>>32);
    for(auto& g:gameProcesses)if(g.active&&g.bossCapable&&g.panel==panel){
        std::wstring label;
        if(area>0&&area<=50&&map>=0){
            SYSTEMTIME t{};GetLocalTime(&t);
            wchar_t clockText[32];swprintf_s(clockText,L"%04u-%02u-%02u %02u:%02u:%02u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
            if(g.seenBossMap!=map||g.seenBossArea!=static_cast<int>(area)){
                std::ofstream log(folder/L"boss-observations.tsv",std::ios::app);

                for(const wchar_t* c=clockText;*c;++c)log.put(static_cast<char>(*c));
                log.put('\t');
                for(auto c:g.name)log.put(static_cast<char>(c));
                log<<'\t'<<map<<'\t'<<area<<'\n';
                g.seenBossMap=map;g.seenBossArea=static_cast<int>(area);
                Status(g.name+L" thấy boss ở khu "+std::to_wstring(area)+L" lúc "+(clockText+11)+L" (map "+std::to_wstring(map)+L").");
            }
            label=L" · boss K"+std::to_wstring(area);
            if(state==BossState::Here)label+=L" · đang ở đây";
            if(state==BossState::Sent)label+=L" · đã gửi";
            if(state==BossState::Blocked)label+=L" · đang bị chặn";
        }else if(state==BossState::Clear){label=L" · chưa thấy boss";g.seenBossMap=-1;g.seenBossArea=0;}
        else if(state==BossState::World){label=L" · chờ vào map";g.seenBossMap=-1;g.seenBossArea=0;}
        else if(state==BossState::Stale)label=L" · chờ bảng khu mới";
        else if(state==BossState::Busy)label=L" · đang mở bảng khu";
        else label=L" · chưa đọc được bảng khu";
        if(label!=g.bossLabel){g.bossLabel=std::move(label);RefreshGameLabel(g);}
        break;
    }
}
