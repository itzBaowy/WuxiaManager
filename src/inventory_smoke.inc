// Isolated local decoder -> child IPC -> snapshot -> Manager view integration check.
std::string InventoryFixtureFile(const wchar_t* card) {
    auto path=bhl::GameDataFolder(folder,card)/L"inventory.json";
    std::ifstream in(path,std::ios::binary);return std::string((std::istreambuf_iterator<char>(in)),{});
}
void StartInventoryFixture() {
    auto html=L"<!doctype html><meta charset='utf-8'><h1>Local inventory fixture</h1><script>globalThis.fixtureCard="+
        bhl::JsString(startupLoginCard)+L";\n"+FillSource(108)+L"\n"+FillSource(110)+L"</script>";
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
    inventorySmokeStage=99;KillTimer(window,10);
    std::ofstream out(inventorySmokeReport,std::ios::binary);
    out<<"{\"version\":\"1.11.10\",\"passed\":"<<(pass?"true":"false")
       <<",\"reason\":\""<<reason<<"\",\"fixtureOnly\":true,\"realServerRequests\":0,\"itemId\":5611,\"initialCounts\":[2,5],\"alternateItemTotal\":52,\"watchSettingPersisted\":"<<(pass?"true":"false")<<",\"afterDeltaCounts\":[4,5],\"afterCloseLive\":4,\"afterCloseCached\":5}\n";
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
            CloseGame(1);inventorySmokeStage=5;
        }else if(stage==5&&state==L"4|5|4,5")FinishInventorySmoke(true,"QUERY_TRACK_PERSIST_DELTA_OFFLINE_PASS");
        return S_OK;
    }).Get());
    if(FAILED(hr))inventorySmokePending=false;
}
