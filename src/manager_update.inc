// Included inside App. Worker owns only copied options/shared state, never HWND/App pointers.
void CheckForUpdates() {
    if(gameOnly||closing||updateFuture.valid())return;
    update::Options options; options.feed=bhl::UpdateFeed;options.publicKey=update::EmbeddedKey();
    options.cache=restartSmokeReport.empty()?update::DefaultCache():restartCache;
    auto state=std::make_shared<UpdateWork>();
    options.cancel=&state->cancelled;
    options.progress=[state](const std::wstring& text,int percent){std::scoped_lock lock(state->mutex);state->progress=text+(percent>=0?L" ("+std::to_wstring(percent)+L"%)":L"");};
    auto package=restartPackage;bool inspectOnly=!updateSmokeReport.empty();
    updateFuture=std::async(std::launch::async,[options,state,package,inspectOnly]{return !package.empty()?update::StageLocal(options,package):inspectOnly?update::Inspect(options,bhl::AppVersion):update::Stage(options,bhl::AppVersion);});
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
        if(result.outcome=="staged"){
            Status(L"Đã tải và xác minh bản mới. Đang khởi động lại Manager…");SetWindowTextW(checkUpdates,L"Đang khởi động lại…");
            update::Options restart;restart.cache=restartSmokeReport.empty()?update::DefaultCache():restartCache;restart.data=fs::absolute(folder);restart.publicKey=update::EmbeddedKey();
            restart.arguments={L"--eco-mode",std::to_wstring(ecoMode)};if(softwareRenderer)restart.arguments.push_back(L"--software-rendering");
            std::vector<DWORD> children;
            for(const auto& g:gameProcesses){
                if(g.active&&g.child&&!g.handle)throw std::runtime_error("Cannot track an open game process. Manager was left open.");
                if(g.handle&&WaitForSingleObject(g.handle,0)!=WAIT_OBJECT_0){children.push_back(g.processId);if(g.active&&!g.stopping){restart.arguments.push_back(L"--open-card");restart.arguments.push_back(g.name);}}
            }
            if(!sessionReportDir.empty()){restart.arguments.push_back(L"--session-report-dir");restart.arguments.push_back(sessionReportDir.wstring());}
            if(!ecoReportDir.empty()){restart.arguments.push_back(L"--eco-report-dir");restart.arguments.push_back(ecoReportDir.wstring());}
            if(!restartSmokeReport.empty()){
                restart.arguments.push_back(L"--restart-resumed-smoke");restart.arguments.push_back(restartSmokeReport.wstring());
                restart.arguments.push_back(L"--restart-test-cache");restart.arguments.push_back(restartCache.wstring());
            }
            update::BeginRestart(restart,result.version,children);
            EnableWindow(window,FALSE);PostMessageW(window,WM_CLOSE,0,0);return;
        }
        auto latest=std::wstring(result.version.begin(),result.version.end());
        if(result.outcome=="available")message=L"Có bản mới "+latest+L". Bạn đang dùng "+bhl::AppVersionText+L".\nĐóng Manager rồi mở lại qua launcher để cập nhật.";
        else if(result.outcome=="ahead")message=L"Bạn đang dùng "+std::wstring(bhl::AppVersionText)+L", mới hơn bản phát hành "+latest+L".";
        else message=L"Bạn đang dùng phiên bản mới nhất: "+std::wstring(bhl::AppVersionText)+L".";
    }catch(const std::exception& e){success=false;message=L"Không hoàn tất được cập nhật. Manager hiện tại vẫn mở; bạn có thể thử lại.\n"+bhl::ErrorText(e);}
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
void StartRestartSmoke(){
    accounts={{L"fixture_one",L"",L"LocalFixture_123!"},{L"fixture_two",L"",L"LocalFixture_123!"}};
    bhl::Save(folder/L"accounts.bin",accounts);std::ofstream(folder/L"restart-smoke.marker")<<"BHL-RESTART-SMOKE-1\n";
    RefreshCards();for(int i=0;i<2;++i){selected=i;StartGame();}hostSmokeStarted=GetTickCount64();
}
void PollRestartSmoke(){
    if(restartSmokeTriggered)return;
    if(gameProcesses.size()!=2||!gameProcesses[0].ready||!gameProcesses[1].ready||gameProcesses[0].ticks<4||gameProcesses[1].ticks<4)return;
    restartSmokeTriggered=true;
    auto before=restartSmokeReport;before+=L".before";
    if(!restartResumed){
        std::ofstream out(before);out<<GetCurrentProcessId()<<' '<<ecoMode<<' '<<softwareRenderer<<' '<<gameProcesses[0].processId<<' '<<gameProcesses[1].processId;out.close();
        PostMessageW(window,WM_COMMAND,CheckUpdates,reinterpret_cast<LPARAM>(checkUpdates));return;
    }
    DWORD oldParent{},oldOne{},oldTwo{};unsigned oldMode{};bool oldSoftware{};
    std::ifstream in(before);bool read=!!(in>>oldParent>>oldMode>>oldSoftware>>oldOne>>oldTwo);
    bool newProcesses=oldParent!=GetCurrentProcessId()&&oldOne!=gameProcesses[0].processId&&oldTwo!=gameProcesses[1].processId;
    bool settings=oldMode==ecoMode&&oldSoftware==softwareRenderer;
    bool accountsOk=accounts.size()==2&&accounts[0].name==L"fixture_one"&&accounts[1].name==L"fixture_two";
    std::ofstream out(restartSmokeReport);
    out<<"{\"version\":\""<<bhl::AppVersion<<"\",\"passed\":"<<(read&&newProcesses&&settings&&accountsOk&&BrowserMuted()?"true":"false")
       <<",\"restoredCards\":2,\"newProcesses\":"<<(newProcesses?"true":"false")<<",\"settingsPreserved\":"<<(settings?"true":"false")
       <<",\"ecoMode\":"<<ecoMode<<",\"softwareRendering\":"<<(softwareRenderer?"true":"false")<<",\"muted\":"<<(BrowserMuted()?"true":"false")<<"}\n";
    out.close();PostMessageW(window,WM_CLOSE,0,0);
}
