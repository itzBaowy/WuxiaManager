#pragma once
#include <string>
#include <vector>
namespace bhl {
inline constexpr unsigned MaxArea = 50; // Observed 10 x 5 selector in build 6498aff26632.
struct AreaText { std::wstring text; double x=0,y=0,w=0,h=0; };
struct AreaScreen {
    unsigned width=0,height=0,current=0;
    bool hud=false,grid=false,target=false;
    double hudX=0,hudY=0,targetX=0,targetY=0;
    std::wstring blocker,error,observations,hudMethod;
};
enum class AreaResult : unsigned { Pending, Success, Already, NotWorld, Blocked, Unreadable,
    Timeout, Unsupported, Busy, Cancelled, WrongBuild, Closed, BrowserError, Resized, SentUnconfirmed, TransportUnavailable, Cooldown, Sent, SendFailed, Selected, SelectedTimeout, PickerUnavailable, AreaMissing, PickerIncompatible, MapUnknown, MapAmbiguous };
enum class AreaHudAction { Wait, Send, Already, Confirmed };
struct AreaReadback {
    unsigned stableTarget=0,sourceArea=0,stableSource=0;
    AreaHudAction Observe(unsigned target,bool sent,const AreaScreen& screen);
};
unsigned ParseArea(const std::wstring& text);
std::wstring AreaResultText(AreaResult result);
AreaScreen AnalyzeAreaScreen(unsigned width,unsigned height,const std::vector<AreaText>& words,
    const std::vector<AreaText>& lines,unsigned target);
// Require consistent, spatially overlapping HUD reads; never use the requested area as evidence.
AreaScreen ResolveAreaHudReads(unsigned width,unsigned height,const std::vector<AreaText>& reads);
AreaScreen ReadAreaScreen(std::vector<unsigned char> png,unsigned target,double viewWidth=0);
}
