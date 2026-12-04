// Main bag only. Snapshots contain item labels/counts, never the whole character record.
void StoreInventory(ICoreWebView2WebMessageReceivedEventArgs* args) {
    if(closing)return;
    LPWSTR source{},raw{};args->get_Source(&source);args->TryGetWebMessageAsString(&raw);
    std::wstring uri=source?source:L"",message=raw?raw:L"";CoTaskMemFree(source);CoTaskMemFree(raw);
    if(!gameOnly){
        if(uri!=L"about:blank"||!inventoryVisible)return;
        if(message==L"BHL_INVENTORY_READ"){RequestInventoryReads();return;}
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
    auto value=message.substr(prefix.size());
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),nullptr,0,nullptr,nullptr);
    if(n<=0)return;
    std::string bytes(n,'\0');WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),bytes.data(),n,nullptr,nullptr);
    auto path=bhl::GameDataFolder(folder,startupLoginCard)/L"inventory.json",tmp=path;tmp+=L".tmp";
    {std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out.write(bytes.data(),bytes.size());out.close();if(!out)return;}
    MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
void UpdateInventoryView() {
    if(closing||gameOnly||!inventoryVisible||!browserShown||gamesVisible||!web)return;
    std::wstring rows=L"[";bool first=true;
    for(const auto& account:accounts){
        std::wstring raw;
        auto path=bhl::GameDataFolder(folder,account.name)/L"inventory.json";
        std::error_code ec;auto size=fs::file_size(path,ec);
        if(!ec&&size<=524288){std::ifstream in(path,std::ios::binary);std::string bytes((std::istreambuf_iterator<char>(in)),{});
            int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),static_cast<int>(bytes.size()),nullptr,0);
            if(n>0){raw.resize(n);MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),static_cast<int>(bytes.size()),raw.data(),n);}}
        bool running=FindWindowW(bhl::GameWindowClass(folder,account.name).c_str(),nullptr)!=nullptr;
        for(const auto& slot:gameProcesses)if(slot.active&&!slot.stopping&&_wcsicmp(slot.name.c_str(),account.name.c_str())==0){
            DWORD code{};if(slot.handle&&GetExitCodeProcess(slot.handle,&code)&&code==STILL_ACTIVE)running=true;
        }
        if(!first)rows+=L",";first=false;
        rows+=L"{account:"+bhl::JsString(account.name)+L",running:"+(running?L"true":L"false")+L",raw:"+bhl::JsString(raw)+L"}";
    }
    rows+=L"]";web->ExecuteScript((L"globalThis.bhlInventoryView?.("+rows+L","+std::to_wstring(inventoryWatch)+L");").c_str(),nullptr);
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
    Status(L"Đọc hành trang từ gói trạng thái game. Kho rương riêng và đồ đang trang bị chưa bao gồm.");
}
