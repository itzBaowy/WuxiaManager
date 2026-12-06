#include "../src/area.h"
#include "../src/ocr.h"
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <source_location>
#include <fstream>
#include <cstring>
void Check(bool value,std::source_location at=std::source_location::current()){
    if(!value)throw std::runtime_error("Area check failed at line "+std::to_string(at.line()));
}
int main(int argc,char**argv){try{
    if(argc==3||argc==4){std::ifstream in(argv[1],std::ios::binary);Check(bool(in));std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),{});auto expected=bhl::ParseArea(std::wstring(argv[2],argv[2]+strlen(argv[2])));Check(expected!=0);auto frame=bhl::ReadAreaScreen(std::move(bytes),expected,argc==4?std::stod(argv[3]):0);std::cout<<"hud="<<frame.hud<<" current="<<frame.current<<" expected="<<expected<<" error="<<frame.error.size()<<" method=";for(auto c:frame.hudMethod)std::cout<<char(c);std::cout<<"\n";for(auto c:frame.observations)std::cout<<char(c);std::cout<<"\n";return frame.hud&&frame.current==expected&&frame.error.empty()&&frame.blocker.empty()?0:1;}
    if(argc==2){std::ifstream in(argv[1],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),{});auto frame=bhl::ReadAreaScreen(std::move(bytes),22);std::cout<<"hud="<<frame.hud<<" current="<<frame.current<<" grid="<<frame.grid<<" target="<<frame.target<<" error="<<frame.error.size()<<"\n";for(auto c:frame.observations)std::cout<<char(c);std::cout<<"\n";return frame.grid&&frame.target?0:1;}
    using namespace bhl;
    Check(ParseArea(L"1")==1&&ParseArea(L"50")==50&&!ParseArea(L"0")&&!ParseArea(L"51")&&!ParseArea(L"1x")&&!ParseArea(L"-1"));
    std::vector<AreaText> words,lines{{L"Khu 15",960,180,50,20}};
    auto hud=AnalyzeAreaScreen(1024,640,words,lines,22);Check(hud.hud&&hud.current==15&&!hud.grid);
    auto shortGlyphs=AnalyzeAreaScreen(1024,640,{},{{L"Khu 22",962,234,45,10}},23);
    Check(shortGlyphs.hud&&shortGlyphs.hudY==209);
    for(unsigned n=1;n<=50;++n)words.push_back({std::to_wstring(n),100.+(n-1)%10*80,260.+(n-1)/10*60,20,20});
    auto grid=AnalyzeAreaScreen(1024,640,words,lines,22);Check(grid.grid&&grid.target&&grid.targetX==190&&grid.targetY==390);
    lines.push_back({L"Vừa giao chiến: thoát chiến 5 giây rồi mới đổi khu.",100,225,600,20});
    Check(!AnalyzeAreaScreen(1024,640,words,lines,22).blocker.empty());
    lines.pop_back();lines.push_back({L"Đổi xong chờ 60 giây · bảo hộ 30 giây",100,565,600,20});
    Check(AnalyzeAreaScreen(1024,640,words,lines,22).blocker.empty());
    auto partial=words;partial.erase(partial.begin()+20,partial.begin()+35);
    Check(!AnalyzeAreaScreen(1024,640,partial,lines,22).grid);
    words.erase(words.begin()+21);auto absent=AnalyzeAreaScreen(1024,640,words,lines,22);Check(absent.grid&&!absent.target);
    lines.push_back({L"Khu 18",960,215,50,20});Check(!AnalyzeAreaScreen(1024,640,words,lines,22).hud);
    std::vector<AreaText> reads{{L"Khu 10",885,466,90,28},{L"Khu 10",885,467,90,28}};
    auto agreed=ResolveAreaHudReads(1024,764,reads);Check(agreed.hud&&agreed.current==10);
    Check(!ResolveAreaHudReads(1024,764,{reads.front()}).hud);
    reads.push_back({L"Khu 1",885,466,90,28});Check(!ResolveAreaHudReads(1024,764,reads).hud);
    reads.pop_back();reads.back().y=580;Check(!ResolveAreaHudReads(1024,764,reads).hud);
    Check(!ResolveAreaHudReads(1024,764,{{L"Khu 51",885,466,90,28},{L"Khu 51",885,466,90,28}}).hud);
    Check(!ResolveAreaHudReads(1024,764,{{L"Khu 10 chat",885,466,90,28},{L"Khu 10 chat",885,466,90,28}}).hud);
    Check(!ResolveAreaHudReads(1024,764,{{L"Khu 10",50,466,90,28},{L"Khu 10",50,466,90,28}}).hud);
    AreaScreen unknown,at8;at8.hud=true;at8.current=8;AreaScreen at9=at8;at9.current=9;
    AreaReadback cold;
    Check(cold.Observe(8,false,unknown)==AreaHudAction::Wait);
    Check(cold.Observe(8,false,at8)==AreaHudAction::Wait);
    Check(cold.Observe(8,false,at8)==AreaHudAction::Already);
    AreaReadback moving;
    Check(moving.Observe(8,false,at9)==AreaHudAction::Wait);
    Check(moving.Observe(8,false,unknown)==AreaHudAction::Wait);
    Check(moving.Observe(8,false,at9)==AreaHudAction::Wait);
    Check(moving.Observe(8,false,at9)==AreaHudAction::Send);
    Check(moving.Observe(8,true,at8)==AreaHudAction::Wait);
    Check(moving.Observe(8,true,unknown)==AreaHudAction::Wait);
    Check(moving.Observe(8,true,at8)==AreaHudAction::Wait);
    Check(moving.Observe(8,true,at8)==AreaHudAction::Confirmed);
    Check(moving.sourceArea==9&&moving.stableTarget==2);
    AreaReadback wrong;Check(wrong.Observe(8,true,at9)==AreaHudAction::Wait);
    Check(wrong.Observe(8,true,at9)==AreaHudAction::Wait);
    at8.grid=true;Check(wrong.Observe(8,true,at8)==AreaHudAction::Wait);
    at8.grid=false;at8.blocker=L"combat";Check(wrong.Observe(8,false,at8)==AreaHudAction::Wait);
    std::cout<<"PASS area input, HUD, grid, blockers, independent crop consensus, cold-frame/readback state machine\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
