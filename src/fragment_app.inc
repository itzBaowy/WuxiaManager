// Session baselines belong to the Manager. Reopening a card or its panel does
// not reset quantities for the current Manager session.
using PinJson=winrt::Windows::Data::Json::JsonArray;
using InventoryJson=winrt::Windows::Data::Json::JsonObject;
static constexpr std::uintmax_t MaxInventoryBytes=524288;
static constexpr double MaxItemQuantity=9007199254740991.0;
struct FragmentQty { long long count=0,bound=0;bool split=true; };
using FragmentCounts=std::map<std::wstring,FragmentQty>;
struct FragmentSnapshot { FragmentCounts counts;bool ready=false,complete=false,known=false; };
std::vector<std::wstring> fragmentPins={L"Mảnh Sơn Tiêu Hồn Cốt",L"Mảnh Kim Hoàn Xà Đảm"};
std::map<std::wstring,FragmentCounts> fragmentBaseline;
std::map<std::wstring,FragmentSnapshot> fragmentCache;
std::string LoadInventoryFile(const std::wstring& cardName){
    const auto path=bhl::GameDataFolder(folder,cardName)/L"inventory.json";
    std::error_code ec;
    const auto size=fs::file_size(path,ec);
    if(ec||size>MaxInventoryBytes)return {};
    std::ifstream in(path,std::ios::binary);
    std::string bytes(static_cast<size_t>(size),'\0');
    if(!in.read(bytes.data(),static_cast<std::streamsize>(bytes.size())))return {};
    return bytes;
}
void LoadFragmentPins(){
    try{
        std::ifstream in(folder/L"fragment-pins.json",std::ios::binary);
        if(!in)return;
        std::error_code ec;
        if(fs::file_size(folder/L"fragment-pins.json",ec)>MaxInventoryBytes||ec)return;
        std::string bytes((std::istreambuf_iterator<char>(in)),{});
        auto arr=PinJson::Parse(winrt::to_hstring(bytes));std::vector<std::wstring> next;
        for(auto v:arr){
            const auto itemName=v.GetString();
            if(itemName.empty()||itemName.size()>128)return;
            next.emplace_back(itemName.c_str());
        }
        fragmentPins=std::move(next);
    }catch(const winrt::hresult_error&){}
}
void EditFragmentPin(const std::wstring& itemName,bool add){
    const auto key=bhl::NormalizeUiText(itemName);
    if(itemName.empty()||itemName.size()>128||key.empty()||itemName.find_first_of(L"\t\r\n")!=std::wstring::npos)return;
    auto next=fragmentPins;
    const auto pos=std::find_if(next.begin(),next.end(),[&](const auto& item){return bhl::NormalizeUiText(item)==key;});
    if(add){if(pos!=next.end())return;next.push_back(itemName);}
    else{if(pos==next.end())return;next.erase(pos);}
    PinJson array;
    for(const auto& item:next)array.Append(winrt::Windows::Data::Json::JsonValue::CreateStringValue(item));
    const auto file=folder/L"fragment-pins.json",tmp=folder/L"fragment-pins.tmp";
    {std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out<<winrt::to_string(array.Stringify());out.close();if(!out){Status(L"Không lưu được tên vật phẩm.");return;}}
    if(!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){Status(L"Không thay được danh sách vật phẩm.");return;}
    fragmentPins=std::move(next);
    for(auto& g:gameProcesses)if(g.active&&g.fragmentsShown)RenderFragmentCard(g);
    UpdateInventoryView();
}
FragmentSnapshot ReadFragmentSnapshot(const std::wstring& cardName){
    FragmentSnapshot result;
    try{
        const auto bytes=LoadInventoryFile(cardName);
        if(bytes.empty())return result;
        const auto obj=InventoryJson::Parse(winrt::to_hstring(bytes));
        result.ready=obj.GetNamedString(L"status")==L"READY";
        result.known=result.ready||obj.GetNamedNumber(L"updatedAt",0)>0;
        result.complete=true;
        for(auto v:obj.GetNamedArray(L"items")){
            auto item=v.GetObject();auto nameValue=item.GetNamedValue(L"name");
            if(nameValue.ValueType()!=winrt::Windows::Data::Json::JsonValueType::String){result.complete=false;continue;}
            const auto key=bhl::NormalizeUiText(nameValue.GetString().c_str());
            if(key.empty()){result.complete=false;continue;}
            const double n=item.GetNamedNumber(L"count");
            if(!std::isfinite(n)||n<1||n>MaxItemQuantity||n!=std::floor(n))return {};
            auto& row=result.counts[key];if(row.count>9007199254740991LL-static_cast<long long>(n))return {};
            row.count+=static_cast<long long>(n);
            const double bound=item.GetNamedNumber(L"bound",-1);
            if(bound<0||bound>n||bound!=std::floor(bound))row.split=false;
            else row.bound+=static_cast<long long>(bound);
        }
    }catch(const winrt::hresult_error&){return {};}
    return result;
}
static FragmentQty Quantity(const FragmentCounts& counts,const std::wstring& key){
    auto it=counts.find(key);return it==counts.end()?FragmentQty{}:it->second;
}
static std::wstring SignedQty(long long value){return (value>0?L"+":L"")+std::to_wstring(value);}
void RenderFragmentCard(GameProcess& g){
    const auto& snapshot=fragmentCache[g.name];
    std::wstring lines;
    if(!g.inventoryCurrent||!snapshot.ready)lines=L"Đang chờ hành trang của nhân vật…";
    else if(!snapshot.complete)lines=L"Đang đối chiếu tên vật phẩm…";
    else{
        const auto base=fragmentBaseline.find(g.name);
        for(const auto& itemName:fragmentPins){
            const auto key=bhl::NormalizeUiText(itemName);const auto qty=Quantity(snapshot.counts,key);
            if(!lines.empty())lines+=L"\r\n";
            lines+=itemName+L": "+std::to_wstring(qty.count);
            if(base!=fragmentBaseline.end())lines+=L" ("+SignedQty(qty.count-Quantity(base->second,key).count)+L")";
            if(qty.count&&qty.split)lines+=L" · khóa "+std::to_wstring(qty.bound)+L" / tự do "+std::to_wstring(qty.count-qty.bound);
        }
        if(lines.empty())lines=L"Ghim tên vật phẩm trong Hành trang.";
    }
    if(Text(g.fragmentText)!=lines)SetWindowTextW(g.fragmentText,lines.c_str());
}
void NotifyInventoryChanged(bool received){
    if(hostWindow)PostMessageW(GetAncestor(hostWindow,GA_ROOT),InventoryChangedMessage,
        reinterpret_cast<WPARAM>(hostWindow),received?1:0);
}
void InventoryChanged(HWND panel,bool received){
    for(auto& g:gameProcesses)if(g.active&&!g.stopping&&g.panel==panel){
        g.inventoryCurrent=received;
        auto& snapshot=fragmentCache[g.name];
        if(received)snapshot=ReadFragmentSnapshot(g.name);
        if(received&&snapshot.ready&&snapshot.complete)fragmentBaseline.try_emplace(g.name,snapshot.counts);
        if(g.fragmentsShown)RenderFragmentCard(g);
        if(inventoryVisible)UpdateInventoryView();
        break;
    }
}
void ToggleFragments(GameProcess& g){
    g.fragmentsShown=!g.fragmentsShown;
    SetWindowTextW(g.fragmentButton,g.fragmentsShown?L"Ẩn mảnh":L"Check mảnh");
    if(g.fragmentsShown){
        RenderFragmentCard(g);
        if(g.child)PostMessageW(g.child,InventoryReadMessage,reinterpret_cast<WPARAM>(window),inventoryWatch);
    }
    Resize();
}
std::wstring FragmentViewData(){
    std::wstring list=L"[";
    for(const auto& itemName:fragmentPins){
        const auto key=bhl::NormalizeUiText(itemName);list+=L"{name:"+bhl::JsString(itemName)+L",rows:[";
        for(const auto& account:accounts){
            auto it=fragmentCache.find(account.name);
            if(it==fragmentCache.end())it=fragmentCache.emplace(account.name,ReadFragmentSnapshot(account.name)).first;
            const auto& snapshot=it->second;const auto qty=Quantity(snapshot.counts,key);
            const bool live=snapshot.ready&&std::any_of(gameProcesses.begin(),gameProcesses.end(),[&](const auto& g){return g.name==account.name&&g.active&&!g.stopping&&g.inventoryCurrent;});
            const bool known=snapshot.known&&snapshot.complete;auto base=fragmentBaseline.find(account.name);
            list+=L"{account:"+bhl::JsString(account.name)+L",live:"+(live?L"true":L"false")+L",count:"+(known?std::to_wstring(qty.count):L"null")+
                L",bound:"+(known&&qty.split?std::to_wstring(qty.bound):L"null")+L",delta:"+(known&&live&&base!=fragmentBaseline.end()?std::to_wstring(qty.count-Quantity(base->second,key).count):L"null")+L"},";
        }
        list+=L"]},";
    }
    return list+L"]";
}
