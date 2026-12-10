// App members: reversible AFK frame gate, native memory target, and diagnostics.
std::wstring EcoSource() {
    return FillSource(107)+L"\nglobalThis.__bhlEcoInitial="+std::to_wstring(ecoMode)+L";\n"+FillSource(106);
}
void EcoMemory(bool low) {
    ComPtr<ICoreWebView2_19> memory;
    ecoMemorySupported=web && SUCCEEDED(web.As(&memory));
    if(!ecoMemorySupported)return;
    auto level=low?COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW:COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_NORMAL;
    ecoMemorySupported=SUCCEEDED(memory->put_MemoryUsageTargetLevel(level));
    COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL actual{};
    ecoMemorySupported=ecoMemorySupported && SUCCEEDED(memory->get_MemoryUsageTargetLevel(&actual)) && actual==level;
    ecoMemoryLow=ecoMemorySupported && low;
}
void SendEcoRate(unsigned mode,int rate) {
    if(hostWindow)PostMessageW(GetAncestor(hostWindow,GA_ROOT),EcoRateMessage,
        reinterpret_cast<WPARAM>(hostWindow),MAKELPARAM(rate+2,mode));
}
void RefreshGameLabel(GameProcess& g) {
    if(!g.label)return;
    auto caption=g.name;
    if(g.areaRequest)caption+=L" — "+std::wstring(bhl::AreaResultText(g.areaResult));
    SetWindowTextW(g.label,(caption+(g.bossPathLabel.empty()?g.bossLabel:g.bossPathLabel)+g.ecoRate).c_str());
}
void SetEcoMode(unsigned value,bool persist=false) {
    if(value!=0&&value!=1&&value!=2&&value!=3&&value!=10&&value!=15)return;
    ecoMode=value;
    if(gameOnly) {
        if(web)web->ExecuteScript((L"globalThis.BhlEco?.setMode("+std::to_wstring(value)+L");").c_str(),nullptr);
        if(!value)EcoMemory(false);
    }else{
        if(persist){std::ofstream out(folder/L"eco-mode.txt",std::ios::binary);out<<value<<'\n';if(!out)Status(L"Đã áp dụng nhưng chưa lưu được chế độ treo.");}
        unsigned old=0;
        for(auto& g:gameProcesses)if(g.active&&!g.stopping&&g.child){
            if(g.ecoCapable){
                g.ecoRate=value?L" · chờ FPS":L"";RefreshGameLabel(g);
                PostMessageW(g.child,EcoModeMessage,value,0);
            }else ++old;
        }
        if(old)Status(L"Có phiên cũ chưa hỗ trợ chế độ treo; mở lại game bằng bản 1.8.3.");
        else Status(value==3?L"VPS Max: tối đa 30 nhịp/giây; hình dừng khi treo, thao tác để xem lại. Kiểm tra tốc độ cày thực tế.":value==1||value==2?L"VPS: giảm vẽ hình, giữ nhịp xử lý game. Thao tác mở lại hình trong 5 giây.":value?L"Đã bật giới hạn nhịp game; tốc độ cập nhật có thể giảm.":L"Đã trả các game về chế độ bình thường.");
    }
}
void WriteEcoReport() {
    if(!web||closing||ecoReportPending||ecoReportDir.empty()||!gameOnly)return;
    ecoReportPending=true;
    auto script=LR"JS(JSON.stringify({version:'1.11.22',measuredAt:Date.now(),worldEntered:performance.getEntriesByName('ef:world').length>0,
        eco:globalThis.BhlEco?.stats()||null,transport:globalThis.BhlAreaTransport?.stats()||null}))JS";
    auto hr=web->ExecuteScript(script,Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this](HRESULT error,LPCWSTR raw)->HRESULT{
        ecoReportPending=false;if(closing||FAILED(error)||!raw)return S_OK;
        auto json=bhl::JsonStringValue(raw);
        if(!json.empty()&&json.back()==L'}'){
            json.pop_back();json+=L",\"memoryApiSupported\":"+std::wstring(ecoMemorySupported?L"true":L"false")+L",\"memoryLow\":"+(ecoMemoryLow?L"true":L"false")+L"}";
            std::ofstream out(ecoReportDir/(bhl::AccountKey(startupLoginCard)+L".json"),std::ios::binary);
            for(auto c:json)if(c<128)out.put(static_cast<char>(c));
        }
        return S_OK;
    }).Get());
    if(FAILED(hr))ecoReportPending=false;
}
