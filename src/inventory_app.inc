// Main bag only. Snapshots contain item labels/counts, never the whole character record.
void StoreInventory(ICoreWebView2WebMessageReceivedEventArgs* args) {
    if(closing)return;
    LPWSTR source{},raw{};args->get_Source(&source);args->TryGetWebMessageAsString(&raw);
    std::wstring uri=source?source:L"",message=raw?raw:L"";CoTaskMemFree(source);CoTaskMemFree(raw);
    if(!gameOnly){
        if(uri!=L"about:blank"||!inventoryVisible)return;
        if(message==L"BHL_INVENTORY_READ"){RequestInventoryReads();return;}
        for(const auto& action:{std::wstring(L"BHL_PIN_ADD|"),std::wstring(L"BHL_PIN_REMOVE|")}){
            if(message.starts_with(action)){EditFragmentPin(message.substr(action.size()),action==L"BHL_PIN_ADD|");return;}
        }
        constexpr std::wstring_view track=L"BHL_INVENTORY_TRACK|";
        if(message.starts_with(track)&&message.size()<track.size()+12){
            auto text=message.substr(track.size());if(text.empty()||text.find_first_not_of(L"0123456789")!=std::wstring::npos)return;
            wchar_t* end{};auto id=wcstoull(text.c_str(),&end,10);if(*end||id<1||id>2147483647)return;
            inventoryWatch=static_cast<unsigned>(id);std::ofstream out(folder/L"inventory-watch.txt");out<<inventoryWatch;out.close();RequestInventoryReads();UpdateInventoryView();
        }return;
    }
    if(fixtureOnly&&!inventoryFixture)return;
    constexpr std::wstring_view prefix=L"BHL_INVENTORY|";
    if((!uri.starts_with(L"https://bathoangluc.online/play/")&&!(inventoryFixture&&uri==L"about:blank"))||!message.starts_with(prefix)||message.size()>524288)return;
    std::string bytes;
    try {
        using winrt::Windows::Data::Json::JsonValue;
        auto snapshot=InventoryJson::Parse(winrt::hstring(message.substr(prefix.size())));
        const auto state=snapshot.GetNamedString(L"status");
        if(state!=L"READY"&&state!=L"WAITING"&&state!=L"DISCONNECTED"&&state!=L"INVALID_DATA")return;
        auto items=snapshot.GetNamedArray(L"items");
        if(items.Size()>4096)return;
        for(auto value:items){
            auto item=value.GetObject();
            const auto id=item.GetNamedNumber(L"id"),count=item.GetNamedNumber(L"count"),stacks=item.GetNamedNumber(L"stacks");
            const auto label=item.GetNamedValue(L"name");
            using winrt::Windows::Data::Json::JsonValueType;
            if(id<1||id>2147483647||id!=std::floor(id)||count<1||count>MaxItemQuantity||count!=std::floor(count)||
               stacks<1||stacks>4096||stacks>count||stacks!=std::floor(stacks)||
               (label.ValueType()!=JsonValueType::Null&&(label.ValueType()!=JsonValueType::String||label.GetString().size()>512)))return;
            if(item.HasKey(L"bound")){
                const auto bound=item.GetNamedNumber(L"bound");
                if(bound<0||bound>count||bound!=std::floor(bound))return;
            }
        }
        // A new page can report WAITING before reading any bag. Keep the last known sample.
        const auto updated=snapshot.GetNamedNumber(L"updatedAt",0);
        if(state!=L"READY"&&updated==0&&items.Size()==0){
            const auto previous=LoadInventoryFile(startupLoginCard);
            InventoryJson old{nullptr};
            if(!previous.empty()&&InventoryJson::TryParse(winrt::to_hstring(previous),old)){
                const auto lastUpdated=old.GetNamedNumber(L"updatedAt",0);
                if(lastUpdated>0&&old.HasKey(L"items")){
                    snapshot.SetNamedValue(L"items",old.GetNamedArray(L"items"));
                    snapshot.SetNamedValue(L"updatedAt",JsonValue::CreateNumberValue(lastUpdated));
                    snapshot.SetNamedValue(L"namesPending",JsonValue::CreateNumberValue(old.GetNamedNumber(L"namesPending",0)));
                }
            }
        }
        bytes=winrt::to_string(snapshot.Stringify());
    } catch(const winrt::hresult_error&) { return; }
    if(bytes.size()>MaxInventoryBytes)return;
    auto path=bhl::GameDataFolder(folder,startupLoginCard)/L"inventory.json",tmp=path;tmp+=L".tmp";
    {std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out.write(bytes.data(),bytes.size());out.close();if(!out)return;}
    if(MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        NotifyInventoryChanged(true);
}
void UpdateInventoryView() {
    if(closing||gameOnly||!inventoryVisible||!browserShown||gamesVisible||!web)return;
    std::wstring rows=L"[";bool first=true;
    for(const auto& account:accounts){
        std::wstring raw;
        try { raw=winrt::to_hstring(LoadInventoryFile(account.name)).c_str(); }
        catch(const winrt::hresult_error&) {}
        bool running=FindWindowW(bhl::GameWindowClass(folder,account.name).c_str(),nullptr)!=nullptr;
        bool current=false;
        for(const auto& slot:gameProcesses)if(slot.active&&!slot.stopping&&_wcsicmp(slot.name.c_str(),account.name.c_str())==0){
            if(slot.handle&&WaitForSingleObject(slot.handle,0)==WAIT_TIMEOUT){
                running=true;
                current=slot.inventoryCurrent;
                break;
            }
        }
        if(!first)rows+=L",";first=false;
        rows+=L"{account:"+bhl::JsString(account.name)+L",running:"+(running?L"true":L"false")+L",current:"+(current?L"true":L"false")+L",raw:"+bhl::JsString(raw)+L"}";
    }
    rows+=L"]";web->ExecuteScript((L"globalThis.bhlInventoryView?.("+rows+L","+std::to_wstring(inventoryWatch)+L","+FragmentViewData()+L");").c_str(),nullptr);
}
void ReadInventory(unsigned item) {
    if(!web||item<1||item>2147483647)return;
    auto script=L"globalThis.BhlInventory?.query("+std::to_wstring(item)+L");";
    web->ExecuteScript(script.c_str(),nullptr);
}
void RequestInventoryReads() {
    unsigned count=0;
    for(const auto& slot:gameProcesses)if(slot.active&&!slot.stopping&&slot.inventoryCapable&&slot.child&&IsWindow(slot.child))
        if(PostMessageW(slot.child,InventoryReadMessage,reinterpret_cast<WPARAM>(window),inventoryWatch))++count;
    Status(count?L"Đã yêu cầu "+std::to_wstring(count)+L" phiên game đọc lại item #"+std::to_wstring(inventoryWatch)+L". Thay đổi đồ tiếp tục tự đồng bộ.":L"Chưa có phiên hỗ trợ đọc lại. Mở card bằng bản Manager hiện tại và vào nhân vật.");
}
void ShowInventory() {
    if(!web){Status(L"Trình duyệt đang khởi động.");return;}
    if(busy){Status(L"Chờ thao tác đăng nhập/điền form hoàn tất rồi mở Hành trang.");return;}
    inventoryVisible=true;browserShown=true;gamesVisible=false;editorOpen=false;
    SetWindowTextW(webTitle,L"HÀNH TRANG · TẤT CẢ TÀI KHOẢN");
    SetWindowTextW(webHint,L"Tìm tên item hoặc ID; số lượng được cộng theo từng tài khoản.");
    auto html=FillSource(109);web->NavigateToString(html.c_str());SetTimer(window,9,1500,nullptr);Resize();RequestInventoryReads();
    Status(L"Đọc hành trang chính từ phiên game của từng card. Kho rương riêng và đồ đang trang bị chưa bao gồm.");
}
