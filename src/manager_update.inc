// Included inside App. Worker owns only copied options/shared state, never HWND/App pointers.
void CheckForUpdates() {
    if(gameOnly||closing||updateFuture.valid())return;
    update::Options options; options.feed=bhl::UpdateFeed;
    HINSTANCE module=GetModuleHandleW(nullptr);
    auto resource=FindResourceW(module,MAKEINTRESOURCEW(201),RT_RCDATA);
    auto loaded=resource?LoadResource(module,resource):nullptr;
    auto key=loaded?static_cast<const unsigned char*>(LockResource(loaded)):nullptr;
    if(!key)throw std::runtime_error("Update public key is missing.");
    options.publicKey.assign(key,key+SizeofResource(module,resource));
    auto state=std::make_shared<UpdateWork>();
    options.cancel=&state->cancelled;
    options.progress=[state](const std::wstring& text,int){std::scoped_lock lock(state->mutex);state->progress=text;};
    updateFuture=std::async(std::launch::async,[options,state]{return update::Inspect(options,bhl::AppVersion);});
    updateWork=state;
    EnableWindow(checkUpdates,FALSE);SetWindowTextW(checkUpdates,L"Đang kiểm tra…");
    updateDisabledObserved=!IsWindowEnabled(checkUpdates);
    Status(L"Đang kiểm tra bản cập nhật…");
    SetTimer(window,11,100,nullptr);
}
void PollUpdateCheck() {
    if(closing||!updateFuture.valid())return;
    if(updateWork){std::scoped_lock lock(updateWork->mutex);if(!updateWork->progress.empty())Status(updateWork->progress);}
    if(updateFuture.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
    KillTimer(window,11);
    update::Result result;std::wstring message;bool success=false;
    try {
        result=updateFuture.get();success=true;
        auto latest=std::wstring(result.version.begin(),result.version.end());
        if(result.outcome=="available")message=L"Có bản mới "+latest+L". Bạn đang dùng "+bhl::AppVersionText+L".\nĐóng Manager rồi mở lại qua launcher để cập nhật.";
        else if(result.outcome=="ahead")message=L"Bạn đang dùng "+std::wstring(bhl::AppVersionText)+L", mới hơn bản phát hành "+latest+L".";
        else message=L"Bạn đang dùng phiên bản mới nhất: "+std::wstring(bhl::AppVersionText)+L".";
    }catch(const std::exception& e){message=L"Không kiểm tra được bản cập nhật. Hãy kiểm tra kết nối rồi thử lại.\n"+bhl::ErrorText(e);}
    updateWork.reset();EnableWindow(checkUpdates,TRUE);SetWindowTextW(checkUpdates,L"Kiểm tra cập nhật");Status(message);
    if(!updateSmokeReport.empty()){
        bool controls=Text(versionLabel)==L"Phiên bản "+std::wstring(bhl::AppVersionText)&&IsWindowVisible(versionLabel)&&IsWindowVisible(checkUpdates)&&IsWindowEnabled(checkUpdates)&&updateDisabledObserved;
        RECT label{},button{},client{};GetWindowRect(versionLabel,&label);GetWindowRect(checkUpdates,&button);GetWindowRect(window,&client);
        bool layout=label.right<=button.left&&button.right<=client.right&&button.top>=client.top&&button.bottom<=client.bottom;
        std::ofstream out(updateSmokeReport,std::ios::binary);
        out<<"{\"version\":\""<<bhl::AppVersion<<"\",\"passed\":"<<(success&&controls&&layout?"true":"false")
            <<",\"versionVisible\":"<<(IsWindowVisible(versionLabel)?"true":"false")<<",\"buttonDisabledWhileChecking\":"<<(updateDisabledObserved?"true":"false")
            <<",\"buttonEnabledAfterCheck\":"<<(IsWindowEnabled(checkUpdates)?"true":"false")<<",\"layoutFits\":"<<(layout?"true":"false")
            <<",\"latestVersion\":\""<<result.version<<"\",\"outcome\":\""<<result.outcome<<"\",\"checked\":"<<(success?"true":"false")<<"}\n";
        out.close();PostMessageW(window,WM_CLOSE,0,0);
    }else MessageBoxW(window,message.c_str(),L"Bát Hoang Manager — Cập nhật",MB_OK|(success?MB_ICONINFORMATION:MB_ICONWARNING));
}
