// Per-user saved world-map destinations. The Manager process owns this file.
struct SavedMap { int id; std::wstring name; };
std::vector<SavedMap> savedMaps;
fs::path mapListPath;
bool mapListWritable=true;
HWND lookupPanel{};
unsigned lookupToken=0;
int replaceMap=-1;
ULONGLONG lookupStarted=0;

static bool ValidMapName(const std::wstring& name) {
    return !name.empty() && name.size()<=128 &&
        std::none_of(name.begin(),name.end(),[](wchar_t c){return c<32;});
}

bool ReadMapList(std::vector<SavedMap>& maps) {
    const auto& path=mapListPath;
    std::error_code ec;
    if (!fs::exists(path,ec)) {
        if(ec)return false;
        for(const auto& d:destinations)maps.push_back({d.id,d.name});
        return true;
    }
    const auto size=fs::file_size(path,ec);
    if(ec||size<8||size>2*1024*1024)return false;
    std::ifstream in(path,std::ios::binary);
    unsigned magic=0,count=0;
    in.read(reinterpret_cast<char*>(&magic),4);in.read(reinterpret_cast<char*>(&count),4);
    if(!in||magic!=0x314d4842||count>4096)return false;
    for(unsigned i=0;i<count;i++){
        int id=-1;unsigned length=0;
        in.read(reinterpret_cast<char*>(&id),4);in.read(reinterpret_cast<char*>(&length),4);
        if(!in||id<0||length<1||length>128)return false;
        std::wstring mapName(length,L'\0');
        in.read(reinterpret_cast<char*>(mapName.data()),length*sizeof(wchar_t));
        if(!in||!ValidMapName(mapName)||std::any_of(maps.begin(),maps.end(),[id](const auto& m){return m.id==id;}))return false;
        maps.push_back({id,std::move(mapName)});
    }
    return in.peek()==std::char_traits<char>::eof()&&!in.bad();
}

void PickSavedMap() {
    const auto index=SendMessageW(mapSelect,CB_GETCURSEL,0,0);
    SetWindowTextW(mapInput,index>=0&&static_cast<size_t>(index)<savedMaps.size()?savedMaps[index].name.c_str():L"");
}

void RefreshMapList(int index) {
    SendMessageW(mapSelect,CB_RESETCONTENT,0,0);
    for(const auto& m:savedMaps){
        const auto text=m.name+L" (ID "+std::to_wstring(m.id)+L")";
        SendMessageW(mapSelect,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(text.c_str()));
    }
    SendMessageW(mapSelect,CB_SETCURSEL,index,0);
    PickSavedMap();
    RefreshBossMaps();
    EnableWindow(mapAdd,mapListWritable);
    EnableWindow(mapEdit,mapListWritable&&!savedMaps.empty());
    EnableWindow(mapDelete,mapListWritable&&!savedMaps.empty());
}

bool CommitMapList(std::vector<SavedMap> next,int selection) {
    if(!mapListWritable||next.size()>4096){Status(L"Danh sách không ghi được hoặc đã đầy.");return false;}
    const auto& path=mapListPath;
    auto temp=path; temp+=L".tmp";
    std::ofstream out(temp,std::ios::binary|std::ios::trunc);
    const unsigned magic=0x314d4842,count=static_cast<unsigned>(next.size());
    out.write(reinterpret_cast<const char*>(&magic),4);out.write(reinterpret_cast<const char*>(&count),4);
    for(const auto& m:next){
        const unsigned length=static_cast<unsigned>(m.name.size());
        out.write(reinterpret_cast<const char*>(&m.id),4);out.write(reinterpret_cast<const char*>(&length),4);
        out.write(reinterpret_cast<const char*>(m.name.data()),length*sizeof(wchar_t));
    }
    out.close();
    if(!out||!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(temp.c_str());Status(L"Không lưu được danh sách bản đồ.");return false;
    }
    savedMaps=std::move(next);RefreshMapList(selection);return true;
}

void DeleteSavedMap() {
    const int i=static_cast<int>(SendMessageW(mapSelect,CB_GETCURSEL,0,0));
    if(!mapListWritable||i<0||static_cast<size_t>(i)>=savedMaps.size())return;
    lookupPanel=nullptr;
    auto next=savedMaps;const auto mapName=next[i].name;next.erase(next.begin()+i);
    const int selection=std::min(i,static_cast<int>(next.size())-1);
    if(CommitMapList(std::move(next),selection))Status(L"Đã xóa "+mapName+L" khỏi danh sách.");
}

static constexpr ULONG_PTR MapLookupTag=0x42484c4d,MapFoundTag=0x42484c46;
struct LookupAnswer { unsigned token; int id; wchar_t text[129]; };

void BeginMapLookup(bool replace) {
    if(!mapListWritable){Status(L"Danh sách bản đồ đang ở chế độ chỉ đọc.");return;}
    const auto mapName=Text(mapInput);
    if(!ValidMapName(mapName)||mapName.find_first_not_of(L' ')==std::wstring::npos){Status(L"Nhập tên đầy đủ của bản đồ.");return;}
    replaceMap=replace?static_cast<int>(SendMessageW(mapSelect,CB_GETCURSEL,0,0)):-1;
    lookupPanel=nullptr;
    if(replace&&(replaceMap<0||static_cast<size_t>(replaceMap)>=savedMaps.size())){Status(L"Chọn bản đồ đã lưu cần sửa.");return;}
    lookupToken=lookupToken%65535+1;
    TravelNameCommand cmd{static_cast<WORD>(lookupToken),0,{}};mapName.copy(cmd.name,mapName.size());
    COPYDATASTRUCT data{MapLookupTag,sizeof(cmd),&cmd};
    // Prefer an authenticated card; a client at the game login screen can also expose its catalog.
    for(bool ready:{true,false})for(const auto& g:gameProcesses){
        if(!g.active||g.stopping||g.ready!=ready||!g.travelNames||!IsWindow(g.child))continue;
        DWORD_PTR ok=0;
        if(SendMessageTimeoutW(g.child,WM_COPYDATA,reinterpret_cast<WPARAM>(window),reinterpret_cast<LPARAM>(&data),
            SMTO_ABORTIFHUNG|SMTO_BLOCK,500,&ok)&&ok){
            lookupPanel=g.panel;lookupStarted=GetTickCount64();Status(L"Đang dò ID của "+mapName+L"…");return;
        }
    }
    Status(L"Mở một card và chờ game tải để dò ID bản đồ.");
}

BOOL ReadMapName(const TravelNameCommand& cmd) {
    if(!web||closing||!cmd.token||cmd.area||!cmd.name[0]||cmd.name[128]!=L'\0')return FALSE;
    auto script=L"globalThis.bhlLookupMap?.("+bhl::JsString(cmd.name)+L")";
    auto hr=web->ExecuteScript(script.c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
        [this,token=cmd.token](HRESULT error,LPCWSTR raw)->HRESULT{
            if(closing||!IsWindow(hostWindow))return S_OK;
            auto value=SUCCEEDED(error)&&raw?bhl::JsonStringValue(raw):L"";
            LookupAnswer answer{token,-1,{}};
            std::wstring info=L"Client chưa cung cấp danh mục bản đồ.";
            if(value==L"MAP_UNKNOWN")info=L"Không tìm thấy bản đồ. Kiểm tra tên đầy đủ.";
            else if(value==L"MAP_AMBIGUOUS")info=L"Tên trùng nhiều bản đồ. Hãy nhập tên có dấu.";
            else if(value.starts_with(L"FOUND|")){
                wchar_t* end{};const auto id=wcstol(value.c_str()+6,&end,10);
                if(end!=value.c_str()+6&&*end==L'|'&&id>=0&&id<INT_MAX&&ValidMapName(end+1)){
                    answer.id=id;info=end+1;
                }
            }
            info.copy(answer.text,info.size());
            COPYDATASTRUCT packet{MapFoundTag,sizeof(answer),&answer};DWORD_PTR ok=0;
            SendMessageTimeoutW(GetAncestor(hostWindow,GA_ROOT),WM_COPYDATA,reinterpret_cast<WPARAM>(hostWindow),
                reinterpret_cast<LPARAM>(&packet),SMTO_BLOCK|SMTO_ABORTIFHUNG,1000,&ok);
            return S_OK;
        }).Get());
    return SUCCEEDED(hr);
}

BOOL AcceptMapLookup(HWND panel,const COPYDATASTRUCT* data) {
    if(!lookupPanel||panel!=lookupPanel||!data||data->dwData!=MapFoundTag||
       data->cbData!=sizeof(LookupAnswer)||!data->lpData)return FALSE;
    const auto& a=*static_cast<const LookupAnswer*>(data->lpData);
    if(a.token!=lookupToken||a.text[128]!=L'\0'||!ValidMapName(a.text))return FALSE;
    lookupPanel=nullptr;
    if(a.id<0){Status(a.text);return TRUE;}
    const auto duplicate=std::find_if(savedMaps.begin(),savedMaps.end(),[&](const auto& m){return m.id==a.id;});
    if(duplicate!=savedMaps.end()&&std::distance(savedMaps.begin(),duplicate)!=replaceMap){
        Status(L"Bản đồ đã có trong danh sách: "+duplicate->name);return TRUE;
    }
    auto next=savedMaps;
    int index=replaceMap;
    if(index<0){index=static_cast<int>(next.size());next.push_back({a.id,a.text});}
    else if(static_cast<size_t>(index)<next.size()) next[index]={a.id,a.text};
    else return FALSE;
    if(CommitMapList(std::move(next),index))
        Status(std::wstring(replaceMap<0?L"Đã thêm ":L"Đã sửa thành ")+a.text+L" (ID "+std::to_wstring(a.id)+L").");
    return TRUE;
}
