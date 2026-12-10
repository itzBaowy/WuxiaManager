HWND bossToggle{},bossMapSelect{},bossNameSelect{},bossPathToggle{};
bool bossPathEnabled=false;
unsigned routeBossType=0;
unsigned bossType=0;
bhl::BossSchedule bossSchedule{};
const wchar_t* SelectedBossName() const {
    const auto* boss=bhl::FindBoss(bossMap,bossType);
    return boss?boss->name:L"Mọi boss";
}
void RefreshBossNames(){
    SendMessageW(bossNameSelect,CB_RESETCONTENT,0,0);
    SendMessageW(bossNameSelect,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Mọi boss"));
    int selectedIndex=0;
    for(const auto& boss:bhl::bossCatalog){
        if(std::find(boss.maps.begin(),boss.maps.end(),bossMap)==boss.maps.end())continue;
        const auto index=SendMessageW(bossNameSelect,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(boss.name));
        if(index<0)continue;
        SendMessageW(bossNameSelect,CB_SETITEMDATA,index,boss.type);
        if(boss.type==bossType)selectedIndex=static_cast<int>(index);
    }
    if(selectedIndex==0)bossType=0;
    SendMessageW(bossNameSelect,CB_SETCURSEL,selectedIndex,0);
}
void SelectBossName(){
    const auto index=SendMessageW(bossNameSelect,CB_GETCURSEL,0,0);
    if(index==CB_ERR)return;
    bossType=static_cast<unsigned>(SendMessageW(bossNameSelect,CB_GETITEMDATA,index,0));
    ToggleBossWatch();
}
bool bossEnabled=false;
unsigned bossGeneration=1,groupArea=0,bossWave=0;
int bossMap=2;
LARGE_INTEGER smokeSignalAt{};
double smokeLastResponseMs=0;
unsigned smokeBossReplies=0;
enum class BossState : unsigned { Clear, World, Stale, Unsupported, Found, Sent, Here, Blocked, Busy, Other, Named, PathWait, PathWalking, PathArrived, PathBlocked, PathBuild, PathAmbiguous, PathManual };
static constexpr ULONG_PTR BossBoardTag=0x42484244;
struct BossBoard { unsigned epoch; int map; uint64_t mask,events; };
void ReadBossSettings(){
    if(!areaSmokeReport.empty())return;
    std::ifstream in(folder/L"boss-watch.txt");int enabled=0,storedMap=2;
    if(in>>enabled)bossEnabled=enabled==1;
    if(in>>storedMap&&storedMap>=0&&storedMap<INT_MAX)bossMap=storedMap;
    unsigned type=0;
    if(in>>type){
        // 1.11.18/19 stored the three desert combo indexes.
        constexpr unsigned legacy[]={0,950,952,963};
        if(bossMap==2&&type<4)type=legacy[type];
        if(bhl::FindBoss(bossMap,type))bossType=type;
    }
    int walk=0;
    if(in>>walk)bossPathEnabled=walk==1;
}
void RefreshBossMaps(){
    if(!bossMapSelect)return;
    SendMessageW(bossMapSelect,CB_RESETCONTENT,0,0);
    std::vector<int> listed;
    auto add=[&](int id,const wchar_t* label){
        if(std::find(listed.begin(),listed.end(),id)!=listed.end())return;
        listed.push_back(id);
        auto index=SendMessageW(bossMapSelect,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label));
        if(index<0)return;
        SendMessageW(bossMapSelect,CB_SETITEMDATA,index,id);
        if(id==bossMap)SendMessageW(bossMapSelect,CB_SETCURSEL,index,0);
    };
    for(auto& d:destinations)add(d.id,d.name);
    for(auto& m:bhl::bossMaps)add(m.id,m.name);
    for(auto& m:savedMaps)add(m.id,m.name.c_str());
    if(SendMessageW(bossMapSelect,CB_GETCURSEL,0,0)==CB_ERR){
        SendMessageW(bossMapSelect,CB_SETCURSEL,2,0);SelectBossMap();
    }
}
void UseBossDestination(){
    if(!mapInput||!mapSelect)return;
    const auto match=std::find_if(savedMaps.begin(),savedMaps.end(),[this](const auto& m){return m.id==bossMap;});
    const auto index=match==savedMaps.end()?-1:static_cast<int>(match-savedMaps.begin());
    SendMessageW(mapSelect,CB_SETCURSEL,index,0);
    SetWindowTextW(mapInput,Text(bossMapSelect).c_str());
}
void SelectBossMap(){
    auto i=SendMessageW(bossMapSelect,CB_GETCURSEL,0,0);
    if(i==CB_ERR)return;
    bossMap=static_cast<int>(SendMessageW(bossMapSelect,CB_GETITEMDATA,i,0));
    RefreshBossNames();UseBossDestination();ToggleBossWatch();
}
void SyncBossMode(GameProcess& g){
    if(!g.child||!g.bossCapable)return;
    const UINT_PTR config=(static_cast<UINT_PTR>(bossGeneration)<<32)|(bossEnabled?static_cast<unsigned>(bossMap)+1:0);
    PostMessageW(g.child,BossModeMessage,reinterpret_cast<WPARAM>(window),static_cast<LPARAM>(config));
    const auto route=(static_cast<UINT_PTR>(bossGeneration)<<32)|bossType|(bossEnabled&&bossPathEnabled?0x1000u:0u);
    PostMessageW(g.child,BossPathModeMessage,reinterpret_cast<WPARAM>(window),static_cast<LPARAM>(route));
}
void ToggleBossWatch(){
    bossEnabled=SendMessageW(bossToggle,BM_GETCHECK,0,0)==BST_CHECKED;
    bossPathEnabled=SendMessageW(bossPathToggle,BM_GETCHECK,0,0)==BST_CHECKED;
    ++bossGeneration;groupArea=0;bossSchedule={};
    const auto label=Text(bossMapSelect);
    if(bossEnabled)UseBossDestination();
    for(auto& g:gameProcesses)if(g.active&&!g.stopping){
        g.bossMask=0;g.bossBoardAt=0;
        SyncBossMode(g);
        g.seenBossMap=-1;g.seenBossArea=0;g.bossPathLabel.clear();
        g.bossLabel=bossEnabled?(g.bossCapable?L" · chờ bảng khu":L" · cần mở lại card"):L"";
        RefreshGameLabel(g);
    }
    if(!areaSmokeReport.empty())return;
    std::ofstream out(folder/L"boss-watch.txt");out<<(bossEnabled?1:0)<<' '<<bossMap<<' '<<bossType<<' '<<(bossPathEnabled?1:0);out.close();
    Status(!out?L"Chưa lưu được tùy chọn boss.":bossEnabled?
        std::wstring(L"Đang theo dõi ")+SelectedBossName()+L" trên "+label+L" cho tất cả card.":L"Đã lưu map theo dõi. Tự vào khu boss đang tắt.");
}
void SetChildBossMode(UINT_PTR config){
    const unsigned epoch=static_cast<unsigned>(config>>32),encoded=static_cast<unsigned>(config);
    if(!epoch||encoded>INT_MAX)return;
    if(epoch==bossGeneration&&bossEnabled==(encoded!=0)&&(!encoded||bossMap==static_cast<int>(encoded-1)))return;
    bossGeneration=epoch;bossEnabled=encoded!=0;bossWave=groupArea=0;
    bossPathEnabled=false;routeBossType=0;
    if(encoded)bossMap=static_cast<int>(encoded-1);
    if(web)web->ExecuteScript(L"globalThis.BhlBossWatch?.reset()",nullptr);
    ConfigureBossSocket();
}
void SetChildBossPathMode(UINT_PTR config){
    const auto epoch=static_cast<unsigned>(config>>32),options=static_cast<unsigned>(config);
    const auto type=options&0xfffu;
    if(epoch!=bossGeneration||options>0x1fffu||(type&&!bhl::FindBoss(bossMap,type)))return;
    bossPathEnabled=bossEnabled&&(options&0x1000u)!=0;
    routeBossType=type;
    ConfigureBossSocket();
}
void ReportBossPath(const std::wstring& message){
    if(!bossEnabled||!bossPathEnabled||!IsWindow(hostWindow))return;
    const auto prefix=L"BHL_BOSS_PATH|"+std::to_wstring(bossGeneration)+L"|";
    if(!message.starts_with(prefix))return;
    const auto state=std::wstring_view(message).substr(prefix.size());
    BossState result;
    if(state==L"WAIT")result=BossState::PathWait;
    else if(state==L"WALKING")result=BossState::PathWalking;
    else if(state==L"ARRIVED")result=BossState::PathArrived;
    else if(state==L"BLOCKED")result=BossState::PathBlocked;
    else if(state==L"BUILD")result=BossState::PathBuild;
    else if(state==L"AMBIGUOUS")result=BossState::PathAmbiguous;
    else if(state==L"MANUAL")result=BossState::PathManual;
    else return;
    const auto packet=(static_cast<UINT_PTR>(bossGeneration)<<32)|static_cast<unsigned>(result);
    PostMessageW(GetAncestor(hostWindow,GA_ROOT),BossNoticeMessage,reinterpret_cast<WPARAM>(hostWindow),static_cast<LPARAM>(packet));
}
void ConfigureBossSocket(){
    if(!gameOnly||!web||closing)return;
    const auto script=L"globalThis.BhlBossSocket?.configure("+std::to_wstring(bossEnabled?bossMap:-1)+L","+
        std::to_wstring(bossEnabled?bossGeneration:0)+L","+std::to_wstring(routeBossType)+L","+
        (bossEnabled&&bossPathEnabled?L"true":L"false")+L")";
    web->ExecuteScript(script.c_str(),nullptr);
}
void FollowBoss(unsigned choice){
    const unsigned area=choice&63;
    const auto type=(choice>>6)&0xfff;
    if(area>50||(type&&!bhl::FindBoss(bossMap,type)))return;
    bossType=type;groupArea=area;bossWave=choice>>18;
    if(area)MoveToBossArea(area);
}
void SendBossBoard(uint64_t mask,uint64_t events){
    BossBoard board{bossGeneration,bossMap,mask,events};
    COPYDATASTRUCT msg{BossBoardTag,sizeof(board),&board};DWORD_PTR result=0;
    SendMessageTimeoutW(GetAncestor(hostWindow,GA_ROOT),WM_COPYDATA,reinterpret_cast<WPARAM>(hostWindow),
        reinterpret_cast<LPARAM>(&msg),SMTO_ABORTIFHUNG|SMTO_BLOCK,250,&result);
}
void ReportBossMask(const wchar_t* start){
    if(!hostWindow||!IsWindow(hostWindow)||!bossEnabled||closing)return;
    wchar_t* end=nullptr;const auto mask=wcstoull(start,&end,16);
    if(end==start||*end!=L'|'||mask>=(1ULL<<50))return;
    const auto next=end+1;
    const auto events=wcstoull(next,&end,16);
    if(end!=next&&!*end&&events<(1ULL<<50))SendBossBoard(mask,events);
}
void MoveToBossArea(unsigned area){
    if(!bossEnabled||!web||closing)return;
    const unsigned epoch=bossGeneration,wave=bossWave;
    auto script=L"globalThis.BhlBossPath?.hasLocalTarget() ? '' : globalThis.BhlBossWatch?.follow("+std::to_wstring(bossMap)+L","+std::to_wstring(area)+L","+std::to_wstring(wave)+L","+std::to_wstring(bossType)+L")";
    web->ExecuteScript(script.c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
        [this,epoch,area,wave](HRESULT error,LPCWSTR raw)->HRESULT{
            if(epoch!=bossGeneration||closing)return S_OK;
            if(!bossEnabled||!IsWindow(hostWindow))return S_OK;
            const auto value=SUCCEEDED(error)&&raw?bhl::JsonStringValue(raw):L"UNSUPPORTED";
            if(!value.empty()&&area==groupArea&&wave==bossWave){
                const auto state=value.substr(0,value.find(L'|'));
                BossState result=BossState::Unsupported;
                if(state==L"WORLD")result=BossState::World;
                else if(state==L"OTHER")result=BossState::Other;
                else if(state==L"STALE")result=BossState::Stale;
                else if(state==L"BLOCKED")result=BossState::Blocked;
                else if(state==L"BUSY")result=BossState::Busy;
                else if(state==L"HERE")result=BossState::Here;
                else if(state==L"SENT")result=BossState::Sent;
                else if(state==L"NAMED")result=BossState::Named;
                const UINT_PTR packet=(static_cast<UINT_PTR>(epoch)<<32)|(area<<8)|static_cast<unsigned>(result);
                PostMessageW(GetAncestor(hostWindow,GA_ROOT),BossNoticeMessage,reinterpret_cast<WPARAM>(hostWindow),static_cast<LPARAM>(packet));
            }
            return S_OK;
        }).Get());
}
void SendGroupArea(GameProcess& g){
    if(!g.active||g.stopping||!g.bossCapable||!IsWindow(g.child))return;
    const UINT_PTR packet=(static_cast<UINT_PTR>(bossGeneration)<<32)|(bossWave<<18)|(bossType<<6)|groupArea;
    PostMessageW(g.child,BossTargetMessage,reinterpret_cast<WPARAM>(window),static_cast<LPARAM>(packet));
}
BOOL AcceptBossBoard(HWND panel,const COPYDATASTRUCT* data){
    if(!bossEnabled||!data->lpData||data->cbData!=sizeof(BossBoard))return FALSE;
    const auto& board=*static_cast<const BossBoard*>(data->lpData);
    if(board.epoch!=bossGeneration||board.map!=bossMap||(board.mask|board.events)>=(1ULL<<50))return FALSE;
    auto source=std::find_if(gameProcesses.begin(),gameProcesses.end(),[&](auto& g){
        return g.active&&!g.stopping&&g.bossCapable&&g.panel==panel;
    });
    if(source==gameProcesses.end())return FALSE;
    const auto now=GetTickCount64();
    uint64_t before=0,others=0;
    for(auto& g:gameProcesses)if(g.active&&!g.stopping&&g.bossBoardAt&&now-g.bossBoardAt<=20000){
        before|=g.bossMask;
        if(g.panel!=panel)others|=g.bossMask;
    }
    const auto seconds=std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    uint64_t eligible=bhl::NonVipBossShards(board.mask);
    if(const auto* boss=bhl::FindBoss(bossMap,bossType)){
        if(boss->signal==bhl::BossSignal::Event)eligible &= board.events;
        else if(boss->signal!=bhl::BossSignal::Present){
            eligible=bossSchedule.Observe(*boss,eligible,seconds,now);
            if(boss->signal==bhl::BossSignal::Timed)eligible &= ~board.events;
        }
    }
    source->bossBoardAt=now;source->bossMask=eligible;
    const auto current=others|eligible,added=current&~before;
    const auto previous=groupArea;
    if(added||!groupArea||!(current&(1ULL<<(groupArea-1)))){
        const auto choices=added?added:current;
        groupArea=choices?static_cast<unsigned>(std::countr_zero(choices))+1:0;
    }
    if(groupArea!=previous){
        bossWave=bossWave%0x3fff+1;
        if(!areaSmokeReport.empty()&&groupArea)QueryPerformanceCounter(&smokeSignalAt);
        for(auto& g:gameProcesses)SendGroupArea(g);
    }else if(groupArea)SendGroupArea(*source); // Fresh board also lets a previously blocked card retry.
    if(!groupArea){source->bossLabel=L" · chưa thấy boss";source->seenBossArea=0;RefreshGameLabel(*source);}
    return TRUE;
}
void BossNotice(HWND panel,UINT_PTR packet){
    if(!bossEnabled||gameOnly)return;
    auto state=static_cast<BossState>(packet&255);
    const unsigned area=(packet>>8)&255;
    if(static_cast<unsigned>(packet>>32)!=bossGeneration||(area&&area!=groupArea))return;
    const int map=bossMap;
    for(auto& g:gameProcesses)if(g.active&&g.bossCapable&&g.panel==panel){
        std::wstring label;
        if(state>=BossState::PathWait&&state<=BossState::PathManual){
            if(!bossPathEnabled||g.stopping)return;
            switch(state){
            case BossState::PathWait:label=L" · chờ tọa độ boss trong khu";break;
            case BossState::PathWalking:label=L" · đang chạy tới boss";break;
            case BossState::PathArrived:label=L" · đã tới ô boss";break;
            case BossState::PathBlocked:label=L" · chưa tới được ô boss";break;
            case BossState::PathBuild:label=L" · phiên game chưa hỗ trợ tìm đường";break;
            case BossState::PathAmbiguous:label=L" · có nhiều boss, chờ đích rõ";break;
            case BossState::PathManual:label=L" · đường đi đã thay đổi";break;
            default:break;
            }
            if(label!=g.bossPathLabel){g.bossPathLabel=std::move(label);RefreshGameLabel(g);}
            return;
        }
        if(state==BossState::Other||state==BossState::World){g.bossMask=0;g.bossBoardAt=0;}
        if(state==BossState::Named){
            label=std::wstring(L" · đã gửi yêu cầu tìm ")+SelectedBossName();
        }else if(area>0&&area<=50&&(state==BossState::Sent||state==BossState::Here||state==BossState::Blocked)){
            if(state==BossState::Sent&&smokeSignalAt.QuadPart&&!areaSmokeReport.empty()){
                LARGE_INTEGER tick{},freq{};QueryPerformanceCounter(&tick);QueryPerformanceFrequency(&freq);
                smokeLastResponseMs=1000.0*(tick.QuadPart-smokeSignalAt.QuadPart)/freq.QuadPart;
                ++smokeBossReplies;
            }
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
        else if(state==BossState::Other)label=L" · chờ đến map đã chọn";
        else if(state==BossState::World){label=L" · chờ vào map";g.seenBossMap=-1;g.seenBossArea=0;}
        else if(state==BossState::Stale)label=L" · chờ bảng khu mới";
        else if(state==BossState::Busy)label=L" · đang mở bảng khu";
        else label=L" · chưa đọc được bảng khu";
        if(label!=g.bossLabel){g.bossLabel=std::move(label);RefreshGameLabel(g);}
        break;
    }
}
