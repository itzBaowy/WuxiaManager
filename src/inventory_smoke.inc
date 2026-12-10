// Local bag tracker, child IPC, saved snapshot and Manager view integration check.
std::string InventoryFixtureFile(const wchar_t* card) {
    auto path=bhl::GameDataFolder(folder,card)/L"inventory.json";
    std::ifstream in(path,std::ios::binary);return std::string((std::istreambuf_iterator<char>(in)),{});
}
void StartInventoryFixture() {
    auto html=L"<!doctype html><meta charset='utf-8'><h1>Local inventory fixture</h1><script>globalThis.fixtureCard="+
        bhl::JsString(startupLoginCard)+L";\n"+FillSource(118)+L"\n"+FillSource(110)+L"</script>";
    web->NavigateToString(html.c_str());
    if(hostWindow)PostMessageW(GetAncestor(hostWindow,GA_ROOT),GameReadyMessage,reinterpret_cast<WPARAM>(hostWindow),1);
}
void StartInventorySmoke() {
    if(fs::exists(folder/L"accounts.bin")){FinishInventorySmoke(false,"EXISTING_VAULT");return;}
    accounts={{L"inv_fixture_one",L"",L"LocalFixture_123!"},{L"inv_fixture_two",L"",L"LocalFixture_123!"}};
    bhl::Save(folder/L"accounts.bin",accounts);RefreshCards();
    inventoryWatch=5611;inventorySmokeStarted=GetTickCount64();
    selected=0;StartGame();selected=1;StartGame();SetTimer(window,10,200,nullptr);
}
void FinishInventorySmoke(bool pass,const char* reason) {
    if(inventorySmokeReport.empty()||inventorySmokeStage==99)return;
    const auto stage=inventorySmokeStage;
    inventorySmokeStage=99;KillTimer(window,10);
    std::ofstream out(inventorySmokeReport,std::ios::binary);
    out<<"{\"version\":\"1.11.21\",\"passed\":"<<(pass?"true":"false")
       <<",\"reason\":\""<<reason<<"\",\"fixtureOnly\":true,\"realServerRequests\":0,\"stage\":"<<stage;
    if(pass)out<<",\"itemId\":5611,\"initialCounts\":[2,5],\"fragmentCountsByName\":[3,6],\"boundAndFreeVerified\":true,\"alternateItemTotal\":52,\"watchSettingPersisted\":true,\"pinPersistenceVerified\":true,\"afterDeltaCounts\":[4,5],\"reconnectVerified\":true,\"afterCloseLive\":4,\"afterCloseCached\":5";
    out<<"}\n";
    out.close();PostMessageW(window,WM_CLOSE,0,0);
}
void PollInventorySmoke() {
    if(closing||inventorySmokeReport.empty()||inventorySmokeStage==99)return;
    if(GetTickCount64()-inventorySmokeStarted>30000){FinishInventorySmoke(false,"TIMEOUT");return;}
    if(inventorySmokePending)return;
    auto first=InventoryFixtureFile(L"inv_fixture_one"),second=InventoryFixtureFile(L"inv_fixture_two");
    if(inventorySmokeStage==0){
        if(gameProcesses.size()!=2||!gameProcesses[0].child||!gameProcesses[1].child||!gameProcesses[0].inventoryCapable||!gameProcesses[1].inventoryCapable)return;
        if(first.find("\"status\":\"READY\"")==std::string::npos||second.find("\"status\":\"READY\"")==std::string::npos)return;
        if(!gameProcesses[0].inventoryCurrent||!gameProcesses[1].inventoryCurrent)return;
        SendMessageW(gameProcesses[0].fragmentButton,BM_CLICK,0,0);
        SendMessageW(gameProcesses[1].fragmentButton,BM_CLICK,0,0);
        const auto card=Text(gameProcesses[0].fragmentText);
        const auto otherCard=Text(gameProcesses[1].fragmentText);
        if(otherCard.find(L"Mảnh Sơn Tiêu Hồn Cốt: 6 (0) · khóa 1 / tự do 5")==std::wstring::npos){
            FinishInventorySmoke(false,"SECOND_FRAGMENT_CARD");return;
        }
        if(card.find(L"Mảnh Sơn Tiêu Hồn Cốt: 3 (0) · khóa 1 / tự do 2")==std::wstring::npos||card.find(L"Mảnh Kim Hoàn Xà Đảm: 3 (0) · khóa 3 / tự do 0")==std::wstring::npos){FinishInventorySmoke(false,"FRAGMENT_CARD");return;}
        ShowInventory();RequestInventoryReads();inventorySmokeStage=1;return;
    }
    if(first.find("\"queriedAt\":0")!=std::string::npos||second.find("\"queriedAt\":0")!=std::string::npos)return;
    UpdateInventoryView();inventorySmokePending=true;
    const auto stage=inventorySmokeStage;
    auto script=LR"JS((()=>{const rows=[...document.querySelectorAll('#watchRows tr')];if(rows.length!==2)return 'WAIT';return [document.getElementById('watchLiveTotal').textContent,document.getElementById('watchCachedTotal').textContent,rows.map(r=>r.cells[1].textContent).join(',')].join('|');})())JS";
    auto hr=web->ExecuteScript(script,Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this,stage](HRESULT error,LPCWSTR value)->HRESULT{
        inventorySmokePending=false;if(closing||stage!=inventorySmokeStage||FAILED(error))return S_OK;
        auto state=bhl::JsonStringValue(value?value:L"null");
        if(stage==1&&state==L"7|—|2,5"){
            web->ExecuteScript(L"document.getElementById('read').click();document.getElementById('watchItem').value='6910';document.getElementById('track').click();",nullptr);inventorySmokeStage=2;
        }else if(stage==2&&state==L"52|—|26,26"&&inventoryWatch==6910){
            unsigned saved{};std::ifstream in(folder/L"inventory-watch.txt");in>>saved;if(saved!=6910)return S_OK;
            web->ExecuteScript(L"document.getElementById('watchItem').value='5611';document.getElementById('track').click();",nullptr);inventorySmokeStage=3;
        }else if(stage==3&&state==L"7|—|2,5"&&inventoryWatch==5611){
            PostMessageW(gameProcesses[0].child,InventoryFixtureDeltaMessage,0,0);inventorySmokeStage=4;
        }else if(stage==4&&state==L"9|—|4,5"){
            if(Text(gameProcesses[0].fragmentText).find(L"Mảnh Sơn Tiêu Hồn Cốt: 5 (+2)")==std::wstring::npos)return S_OK;
            PostMessageW(gameProcesses[0].child,InventoryFixtureDeltaMessage,1,0);inventorySmokeStage=5;
        }else if(stage==5&&state==L"5|4|4,5"){
            if(Text(gameProcesses[0].fragmentText).find(L"Đang chờ")==std::wstring::npos)return S_OK;
            PostMessageW(gameProcesses[0].child,InventoryFixtureDeltaMessage,2,0);inventorySmokeStage=6;
        }else if(stage==6&&state==L"9|—|4,5"){
            if(Text(gameProcesses[0].fragmentText).find(L"Mảnh Sơn Tiêu Hồn Cốt: 5 (+2)")==std::wstring::npos)return S_OK;
            CloseGame(1);inventorySmokeStage=7;
        }else if(stage==7&&state==L"4|5|4,5"){
            web->ExecuteScript(L"document.getElementById('pinName').value='Khai Linh Thạch';document.getElementById('pinAdd').click();",nullptr);
            inventorySmokeStage=8;
        }else if(stage==8){
            LoadFragmentPins();
            if(fragmentPins.size()!=3||fragmentPins.back()!=L"Khai Linh Thạch")return S_OK;
            web->ExecuteScript(L"document.querySelector('#pinRows h3:last-of-type button')?.click();",nullptr);
            inventorySmokeStage=9;
        }else if(stage==9){
            LoadFragmentPins();
            if(fragmentPins.size()==2)FinishInventorySmoke(true,"BAG_QUERY_PINS_DELTA_RECONNECT_OFFLINE_PASS");
        }
        return S_OK;
    }).Get());
    if(FAILED(hr))inventorySmokePending=false;
}
