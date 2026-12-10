#include "area.h"
#include "ocr.h"
#include "area_ocr_config.h"
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Storage.Streams.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace bhl {
unsigned ParseArea(const std::wstring& text) {
    if(text.empty()||text.size()>2)return 0;
    unsigned value=0;
    for(wchar_t c:text){if(c<L'0'||c>L'9')return 0;value=value*10+c-L'0';}
    return value>=1&&value<=MaxArea?value:0;
}
std::wstring AreaResultText(AreaResult r) {
    switch(r){
    case AreaResult::Selected:return L"Đã chuyển lựa chọn cho game";
    case AreaResult::SelectedTimeout:return L"Game chưa trả danh sách khu";
    case AreaResult::PickerUnavailable:return L"Danh sách khu đã thay đổi hoặc đã đóng";
    case AreaResult::PickerIncompatible:return L"Không nhận diện được hàm hoặc dữ liệu chọn khu của game";
    case AreaResult::MapUnknown:return L"Không tìm thấy tên bản đồ";
    case AreaResult::MapAmbiguous:return L"Tên trùng nhiều bản đồ; nhập tên đầy đủ có dấu";
    case AreaResult::AreaMissing:return L"Game không có khu này trong danh sách";
    case AreaResult::Sent:return L"Đã gửi yêu cầu";
    case AreaResult::SendFailed:return L"Gửi yêu cầu thất bại";
    case AreaResult::Pending:return L"Đang đổi khu";
    case AreaResult::Success:return L"Đã đổi khu";
    case AreaResult::Already:return L"Đã ở khu cần đến";
    case AreaResult::NotWorld:return L"Chưa vào nhân vật";
    case AreaResult::Blocked:return L"Game đang chặn đổi khu";
    case AreaResult::Unreadable:return L"Chưa đọc được bảng khu";
    case AreaResult::Timeout:return L"Chưa nhận được kết quả gửi";
    case AreaResult::Unsupported:return L"Mở lại phiên bằng Manager hiện tại";
    case AreaResult::Busy:return L"Game đang bận";
    case AreaResult::Cancelled:return L"Đã hủy";
    case AreaResult::WrongBuild:return L"Build game chưa hỗ trợ";
    case AreaResult::Closed:return L"Game đã đóng";
    case AreaResult::BrowserError:return L"Lỗi đọc trình duyệt";
    case AreaResult::SentUnconfirmed:return L"Đã gửi; chưa xác nhận khu đến";
    case AreaResult::TransportUnavailable:return L"Chưa có kết nối game duy nhất";
    case AreaResult::Cooldown:return L"Đang chờ hồi đổi khu";
    case AreaResult::Resized:return L"Kích thước đã đổi; hãy thử lại";
    }return L"Chưa xác định";
}
static unsigned OcrNumber(std::wstring text) {
    for(auto& c:text){if(c==L'I'||c==L'i'||c==L'l'||c==L'|')c=L'1';else if(c==L'O'||c==L'o')c=L'0';}
    return ParseArea(text);
}
AreaHudAction AreaReadback::Observe(unsigned target,bool sent,const AreaScreen& screen) {
    if(!target||target>MaxArea||!screen.hud||!screen.current||screen.current>MaxArea||
        (sent&&screen.grid)||!screen.error.empty()||!screen.blocker.empty()){
        stableTarget=stableSource=0;return AreaHudAction::Wait;
    }
    if(screen.current==target){
        stableSource=0;
        return ++stableTarget>=2?(sent?AreaHudAction::Confirmed:AreaHudAction::Already):AreaHudAction::Wait;
    }
    stableTarget=0;
    if(!sent){
        if(sourceArea!=screen.current){sourceArea=screen.current;stableSource=0;}
        if(++stableSource>=2)return AreaHudAction::Send;
    }
    return AreaHudAction::Wait;
}
// Locate the repeated rectangular cells when Windows OCR omits isolated digits.
// The unique cooldown/protection footer is required, so other game grids do not qualify.
static void AreaGridPixels(AreaScreen& result,const std::vector<unsigned char>& pixels,
    const std::vector<AreaText>& words,const std::vector<AreaText>& lines,unsigned target) {
    const int width=int(result.width),height=int(result.height);
    const AreaText* footer=nullptr;
    for(const auto& line:lines){auto text=NormalizeUiText(line.text);
        if(text.find(L"xong")!=text.npos&&text.find(L"bao")!=text.npos&&text.find(L"30")!=text.npos)footer=&line;
    }
    AreaText joined;
    if(!footer)for(const auto& anchor:words)if(NormalizeUiText(anchor.text)==L"xong"){
        std::vector<const AreaText*> row;
        for(const auto& word:words)if(std::abs(word.y-anchor.y)<=std::max(6.,anchor.h))row.push_back(&word);
        std::sort(row.begin(),row.end(),[](auto a,auto b){return a->x<b->x;});
        std::wstring text;for(auto word:row)text+=NormalizeUiText(word->text);
        result.observations+=L"footer="+text+L" ";
        if(text.find(L"bao")!=text.npos&&text.find(L"30")!=text.npos&&!row.empty()){
            joined={text,row.front()->x,anchor.y,1,anchor.h};footer=&joined;break;
        }
    }
    if(!footer||pixels.size()!=size_t(width)*height*4)return;
    auto delta=[&](int x1,int y1,int x2,int y2){int sum=0;for(int c=0;c<3;++c)sum+=std::abs(int(pixels[(size_t(y1)*width+x1)*4+c])-int(pixels[(size_t(y2)*width+x2)*4+c]));return sum>90;};
    struct Segment{int x,y,h;};std::vector<Segment> segments;
    for(int x=1;x<width;++x){int start=-1;
        for(int y=int(height*.1);y<int(footer->y);++y){bool edge=delta(x-1,y,x,y);
            if(edge&&start<0)start=y;
            if((!edge||y+1>=int(footer->y))&&start>=0){int h=y-start;
                if(h>=18&&h<=height/4)segments.push_back({x,start,h});start=-1;
            }
        }
    }
    result.observations+=L"segments="+std::to_wstring(segments.size())+L" ";
    if(segments.size()>4000)return;
    struct Rect{double x,y,w,h;};std::vector<Rect> rectangles;
    auto horizontal=[&](int left,int right,int y){
        if(y<1||y>=height)return false;int gaps=0,maxGap=0,hits=0,total=0;
        for(int x=left+2;x<right-2;++x){++total;if(delta(x,y-1,x,y)){++hits;gaps=0;}else{++gaps;maxGap=std::max(maxGap,gaps);}}
        return total>0&&hits>=total*.85&&maxGap<=3;
    };
    for(const auto&a:segments)for(const auto&b:segments){
        int w=b.x-a.x;if(w<20||w>width/5||std::abs(a.y-b.y)>2||std::abs(a.h-b.h)>3)continue;
        bool top=false,bottom=false;
        for(int d=-2;d<=2;++d){top|=horizontal(a.x,b.x,a.y+d);bottom|=horizontal(a.x,b.x,a.y+a.h+d);}
        if(!top||!bottom)continue;
        bool duplicate=false;for(const auto&r:rectangles)if(std::abs(r.x-a.x)<4&&std::abs(r.y-a.y)<4&&std::abs(r.w-w)<5&&std::abs(r.h-a.h)<5){duplicate=true;break;}
        if(!duplicate)rectangles.push_back({double(a.x),double(a.y),double(w),double(a.h)});
    }
    result.observations+=L"rectangles="+std::to_wstring(rectangles.size())+L" ";
    if(rectangles.size()>300)return;
    unsigned best=0;bool ambiguous=false;Rect first{},destination{};double bestDy=0;bool targetFound=false;
    for(const auto&a:rectangles)for(const auto&b:rectangles)for(const auto&c:rectangles){
        double dx=b.x-a.x,dy=c.y-a.y;
        if(dx<a.w||dx>a.w*1.5||dy<a.h||dy>a.h*1.5||std::abs(b.y-a.y)>3||std::abs(c.x-a.x)>3||
            std::abs(a.w-b.w)>4||std::abs(a.h-c.h)>4||a.x+9*dx+a.w>width+3||a.y+4*dy+a.h>footer->y+2||
            footer->y-(a.y+4*dy+a.h)>dy||std::abs(a.x-footer->x)>dx)continue;
        unsigned count=0;bool found=false;Rect selected{};
        for(unsigned n=1;n<=MaxArea;++n){double x=a.x+(n-1)%10*dx,y=a.y+(n-1)/10*dy;
            for(const auto&r:rectangles)if(std::abs(r.x-x)<4&&std::abs(r.y-y)<4&&std::abs(r.w-a.w)<5&&std::abs(r.h-a.h)<5){++count;if(n==target){selected=r;found=true;}break;}
        }
        if(count<46)continue;
        if(count>best){best=count;first=a;destination=selected;bestDy=dy;targetFound=found;ambiguous=false;}
        else if(count==best&&std::abs(a.x-first.x)+std::abs(a.y-first.y)>8)ambiguous=true;
    }
    result.observations+=L"gridCells="+std::to_wstring(best)+L" ambiguous="+std::to_wstring(ambiguous)+L" ";
    if(!best||ambiguous)return;
    result.grid=true;result.target=targetFound;
    if(targetFound){result.targetX=destination.x+destination.w/2;result.targetY=destination.y+destination.h/2;}
    for(const auto& line:lines){
        if(line.y<first.y-bestDy*1.5||line.y>=first.y-line.h*.4||line.x<first.x-10)continue;
        auto n=NormalizeUiText(line.text);
        if(n.find(L"vuagiaochien")!=n.npos||n.find(L"thoatchien")!=n.npos||n.find(L"khongthe")!=n.npos||n.find(L"khongduoc")!=n.npos||
            (n.find(L"cho")!=n.npos&&n.find(L"giay")!=n.npos))result.blocker=line.text;
    }
}
AreaScreen AnalyzeAreaScreen(unsigned width,unsigned height,const std::vector<AreaText>& words,
    const std::vector<AreaText>& lines,unsigned target) {
    AreaScreen result;result.width=width;result.height=height;
    if(!width||!height||!target||target>MaxArea)return result;
    unsigned hudCount=0;
    for(const auto& line:lines){
        auto normalized=NormalizeUiText(line.text);
        if(normalized==L"bandagucnga")result.blocker=L"Nhân vật đang gục ngã.";
        if(!normalized.starts_with(L"khu")||line.x<width*.75||line.y<height*.1||line.y>height*.8)continue;
        auto area=OcrNumber(normalized.substr(3));if(!area)continue;
        ++hudCount;result.current=area;result.hudX=line.x+line.w/2;
        // In the captured HUD, the centre of the icon is about 30 px above a 45 px
        // two-digit label. Short OCR glyph boxes can underestimate that distance.
        const double labelOffset=line.w*(area<10?0.8:2.0/3.0);
        result.hudY=line.y+line.h/2-std::max(2*line.h,labelOffset);
    }
    result.hud=hudCount==1&&result.hudY>0;
    std::array<std::vector<const AreaText*>,MaxArea+1> numbers;
    for(const auto& word:words){auto n=OcrNumber(word.text);if(n)numbers[n].push_back(&word);}
    unsigned bestCount=0;double gridX=0,gridY=0,gridDx=0,gridDy=0;
    bool ambiguous=false;const AreaText* chosen=nullptr;
    for(auto a:numbers[1])for(auto b:numbers[2])for(auto c:numbers[11]){
        double dx=b->x-a->x,dy=c->y-a->y;
        if(dx<14||dy<18||std::abs(b->y-a->y)>std::max(4.,a->h*.7)||
            std::abs(c->x-a->x)>dx*.2||a->x<0||a->y<height*.1||
            a->x+9*dx>width||a->y+4*dy>height)continue;
        unsigned count=0;const AreaText* candidate=nullptr;
        for(unsigned n=1;n<=MaxArea;++n){
            double x=a->x+(n-1)%10*dx,y=a->y+(n-1)/10*dy,score=1e9;
            const AreaText* match=nullptr;
            for(auto word:numbers[n]){
                double ex=std::abs(word->x-x)/dx,ey=std::abs(word->y-y)/dy;
                if(ex<=.22&&ey<=.25&&ex+ey<score){score=ex+ey;match=word;}
            }
            if(match){++count;if(n==target)candidate=match;}
        }
        if(count<42)continue;
        if(bestCount&&std::abs(gridX-a->x)+std::abs(gridY-a->y)>dx*.5)ambiguous=true;
        if(count>bestCount){bestCount=count;gridX=a->x;gridY=a->y;gridDx=dx;gridDy=dy;chosen=candidate;}
    }
    if(bestCount&&!ambiguous){
        result.grid=true;
        if(chosen){result.target=true;result.targetX=chosen->x+chosen->w/2;result.targetY=chosen->y+chosen->h/2;}
        for(const auto& line:lines){
            if(line.y<gridY-gridDy*1.5||line.y>=gridY-line.h*.4||line.x<gridX-gridDx||line.x>gridX+9*gridDx)continue;
            auto n=NormalizeUiText(line.text);
            if(n.find(L"vuagiaochien")!=n.npos||n.find(L"thoatchien")!=n.npos||
                n.find(L"khongthe")!=n.npos||n.find(L"khongduoc")!=n.npos||
                (n.find(L"cho")!=n.npos&&n.find(L"giay")!=n.npos))result.blocker=line.text;
        }
    }
    return result;
}
AreaScreen ResolveAreaHudReads(unsigned width,unsigned height,const std::vector<AreaText>& reads) {
    AreaScreen result;result.width=width;result.height=height;
    unsigned count=0;AreaScreen first;
    for(const auto& line:reads){
        auto candidate=AnalyzeAreaScreen(width,height,{}, {line},1);
        if(!candidate.hud)continue;
        if(!count)first=candidate;
        else if(candidate.current!=first.current||std::abs(candidate.hudX-first.hudX)>line.h||
            std::abs(candidate.hudY-first.hudY)>line.h)return result;
        ++count;
    }
    if(count>=AreaOcrConfig::MinAgreeingCrops){result=first;result.hudMethod=L"blue-hud-crops";}
    return result;
}
static AreaScreen ReadBlueHud(const winrt::Windows::Media::Ocr::OcrEngine& engine,
    const std::vector<unsigned char>& pixels,unsigned width,unsigned height,double viewWidth) {
    using namespace winrt::Windows::Graphics::Imaging;
    using namespace winrt::Windows::Storage::Streams;
    using namespace AreaOcrConfig;
    AreaScreen unknown;
    const double scale=viewWidth>0?width/viewWidth:1.;
    if(!std::isfinite(scale)||scale<.5||scale>4||pixels.size()!=size_t(width)*height*4)return unknown;
    const int right=int(width)-int(std::lround(RightMargin*scale));
    const int cropWidth=int(std::lround(StripWidth*scale)),left=right-cropWidth;
    const int cropHeight=int(std::lround(TileHeight*scale)),pad=int(std::lround(Padding*scale));
    const int outWidth=cropWidth+pad*2,outHeight=cropHeight+pad*2;
    const int step=std::max(1,int(std::lround(scale)));
    if(left<0||right>int(width)||cropWidth<1||cropHeight<1||outHeight>int(height))return unknown;
    std::vector<AreaText> reads;
    for(int top=int(height*MinY);top+cropHeight<=int(height*MaxY);top+=step){
        std::vector<unsigned char> tile(size_t(outWidth)*outHeight*4,255);
        for(int y=0;y<cropHeight;++y)for(int x=0;x<cropWidth;++x){
            // Blue separates the gray HUD text from the orange/brown map behind it.
            auto blue=pixels[(size_t(top+y)*width+left+x)*4];
            auto at=(size_t(y+pad)*outWidth+x+pad)*4;
            tile[at]=tile[at+1]=tile[at+2]=blue;
        }
        DataWriter writer;writer.WriteBytes(tile);
        auto bitmap=SoftwareBitmap::CreateCopyFromBuffer(writer.DetachBuffer(),BitmapPixelFormat::Bgra8,
            outWidth,outHeight,BitmapAlphaMode::Ignore);
        auto text=engine.RecognizeAsync(bitmap).get();
        for(const auto& line:text.Lines()){
            double x1=outWidth,y1=outHeight,x2=0,y2=0;
            for(const auto& word:line.Words()){auto r=word.BoundingRect();
                x1=std::min(x1,double(r.X));y1=std::min(y1,double(r.Y));
                x2=std::max(x2,double(r.X+r.Width));y2=std::max(y2,double(r.Y+r.Height));}
            // Reject clipped glyphs, including a partially cropped final digit.
            if(x2<=x1||y2<=y1||x1<pad+scale||x2>pad+cropWidth-scale||
                y1<pad+scale||y2>pad+cropHeight-scale)continue;
            AreaText read{std::wstring(line.Text()),left+x1-pad,top+y1-pad,x2-x1,y2-y1};
            if(AnalyzeAreaScreen(width,height,{}, {read},1).hud)reads.push_back(std::move(read));
        }
    }
    return ResolveAreaHudReads(width,height,reads);
}
AreaScreen ReadAreaScreen(std::vector<unsigned char> png,unsigned target,double viewWidth) {
    AreaScreen result;
    try{
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        struct Uninit{~Uninit(){winrt::uninit_apartment();}}uninit;
        using namespace winrt::Windows::Storage::Streams;
        using namespace winrt::Windows::Graphics::Imaging;
        using namespace winrt::Windows::Media::Ocr;
        auto engine=OcrEngine::TryCreateFromUserProfileLanguages();
        if(!engine){auto lang=winrt::Windows::Globalization::Language(L"en-US");if(OcrEngine::IsLanguageSupported(lang))engine=OcrEngine::TryCreateFromLanguage(lang);}
        if(!engine){result.error=L"Windows chưa có bộ OCR.";return result;}
        InMemoryRandomAccessStream stream;DataWriter writer(stream.GetOutputStreamAt(0));
        writer.WriteBytes(png);writer.StoreAsync().get();writer.DetachStream();
        auto decoder=BitmapDecoder::CreateAsync(stream).get();
        double scale=std::min(1.,static_cast<double>(OcrEngine::MaxImageDimension())/std::max(decoder.PixelWidth(),decoder.PixelHeight()));
        BitmapTransform transform;transform.ScaledWidth(std::max(1u,static_cast<unsigned>(decoder.PixelWidth()*scale)));
        transform.ScaledHeight(std::max(1u,static_cast<unsigned>(decoder.PixelHeight()*scale)));
        auto bitmap=decoder.GetSoftwareBitmapAsync(BitmapPixelFormat::Bgra8,BitmapAlphaMode::Ignore,transform,
            ExifOrientationMode::IgnoreExifOrientation,ColorManagementMode::DoNotColorManage).get();
        auto text=engine.RecognizeAsync(bitmap).get();std::vector<AreaText> words,lines;
        for(const auto& line:text.Lines()){
            double left=bitmap.PixelWidth(),top=bitmap.PixelHeight(),right=0,bottom=0;
            for(const auto& word:line.Words()){
                auto r=word.BoundingRect();words.push_back({std::wstring(word.Text()),r.X,r.Y,r.Width,r.Height});
                left=std::min(left,double(r.X));top=std::min(top,double(r.Y));right=std::max(right,double(r.X+r.Width));bottom=std::max(bottom,double(r.Y+r.Height));
            }
            if(right>left&&bottom>top)lines.push_back({std::wstring(line.Text()),left,top,right-left,bottom-top});
        }
        result=AnalyzeAreaScreen(bitmap.PixelWidth(),bitmap.PixelHeight(),words,lines,target);
        if(result.hud)result.hudMethod=L"windows-full-frame";
        if(!result.grid||(!result.hud&&!result.current)){
            std::vector<unsigned char> pixels(size_t(bitmap.PixelWidth())*bitmap.PixelHeight()*4);
            winrt::Windows::Storage::Streams::Buffer buffer(static_cast<unsigned>(pixels.size()));bitmap.CopyToBuffer(buffer);
            DataReader::FromBuffer(buffer).ReadBytes(pixels);
            // An ambiguous full-frame HUD stays unknown; do not override conflicting evidence.
            if(!result.hud&&!result.current){
                auto hud=ReadBlueHud(engine,pixels,bitmap.PixelWidth(),bitmap.PixelHeight(),viewWidth);
                if(hud.hud){result.hud=true;result.current=hud.current;result.hudX=hud.hudX;result.hudY=hud.hudY;result.hudMethod=hud.hudMethod;}
            }
            if(!result.grid)AreaGridPixels(result,pixels,words,lines,target);
        }
        for(const auto& word:words)if(result.observations.size()<10000)result.observations+=word.text+L"@"+std::to_wstring(int(word.x))+L","+std::to_wstring(int(word.y))+L" ";
    }catch(...){result.error=L"Không đọc được bảng khu bằng OCR.";}
    return result;
}
}
