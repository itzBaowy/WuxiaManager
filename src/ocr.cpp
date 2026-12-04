#include "ocr.h"
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Storage.Streams.h>
#include <algorithm>
#include <cwctype>

namespace bhl {
std::wstring NormalizeUiText(const std::wstring& text) {
    int count = NormalizeString(NormalizationD, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (count <= 0) return {};
    std::wstring decomposed;
    for(unsigned retry=0;retry<10;++retry){
        decomposed.resize(count);
        int actual=NormalizeString(NormalizationD,text.data(),static_cast<int>(text.size()),decomposed.data(),count);
        if(actual>0){count=actual;break;}
        if(GetLastError()!=ERROR_INSUFFICIENT_BUFFER||actual>=0)return {};
        count=-actual;
        if(retry==9)return {};
    }
    decomposed.resize(count);
    std::wstring result;
    for (wchar_t c : decomposed) {
        if (c == L'đ' || c == L'Đ') c = L'd';
        WORD type{}; GetStringTypeW(CT_CTYPE3, &c, 1, &type);
        if (type & (C3_NONSPACING | C3_DIACRITIC)) continue;
        c = static_cast<wchar_t>(towlower(c));
        if ((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'_') result += c;
    }
    return result;
}
bool MatchesResumeAccount(const std::wstring& text, const std::wstring& account) {
    auto normalized = NormalizeUiText(text);
    return normalized == L"vaolaitaikhoan" + NormalizeUiText(account);
}
bool MatchesCharacterSelection(const std::vector<std::wstring>& lines) {
    bool title = false, enter = false;
    for (const auto& line : lines) {
        auto text = NormalizeUiText(line);
        title |= text == L"chonnhanvat";
        enter |= text == L"vaogame";
    }
    return title && enter;
}
ResumeButton FindResumeButton(std::vector<unsigned char> png, const std::wstring& account) {
    ResumeButton result;
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        struct Uninit { ~Uninit() { winrt::uninit_apartment(); } } uninit;
        using namespace winrt::Windows::Storage::Streams;
        using namespace winrt::Windows::Graphics::Imaging;
        using namespace winrt::Windows::Media::Ocr;
        auto engine = OcrEngine::TryCreateFromUserProfileLanguages();
        if (!engine) {
            auto language = winrt::Windows::Globalization::Language(L"en-US");
            if (OcrEngine::IsLanguageSupported(language)) engine = OcrEngine::TryCreateFromLanguage(language);
        }
        if (!engine) { result.error = L"Windows chưa có bộ nhận dạng chữ OCR. Hãy bấm vào lại tài khoản trong game bằng tay."; return result; }
        InMemoryRandomAccessStream stream;
        DataWriter writer(stream.GetOutputStreamAt(0));
        writer.WriteBytes(png); writer.StoreAsync().get(); writer.DetachStream();
        auto decoder = BitmapDecoder::CreateAsync(stream).get();
        double scale = std::min(1.0, static_cast<double>(OcrEngine::MaxImageDimension()) / std::max(decoder.PixelWidth(), decoder.PixelHeight()));
        BitmapTransform transform;
        transform.ScaledWidth(std::max(1u, static_cast<unsigned>(decoder.PixelWidth() * scale)));
        transform.ScaledHeight(std::max(1u, static_cast<unsigned>(decoder.PixelHeight() * scale)));
        auto bitmap = decoder.GetSoftwareBitmapAsync(BitmapPixelFormat::Bgra8, BitmapAlphaMode::Ignore, transform,
            ExifOrientationMode::IgnoreExifOrientation, ColorManagementMode::DoNotColorManage).get();
        result.imageWidth = bitmap.PixelWidth(); result.imageHeight = bitmap.PixelHeight();
        auto read = engine.RecognizeAsync(bitmap).get();
        std::vector<std::wstring> lines;
        for (const auto& line : read.Lines()) {
            lines.emplace_back(line.Text());
            if (result.observations.size() < 4000) result.observations += std::wstring(line.Text()) + L"\n";
        }
        result.characterSelection = MatchesCharacterSelection(lines);
        unsigned matches = 0;
        for (const auto& line : read.Lines()) {
            if (!MatchesResumeAccount(std::wstring(line.Text()), account)) continue;
            double left = result.imageWidth, top = result.imageHeight, right = 0, bottom = 0;
            for (const auto& word : line.Words()) {
                auto r = word.BoundingRect();
                left = std::min(left, static_cast<double>(r.X)); top = std::min(top, static_cast<double>(r.Y));
                right = std::max(right, static_cast<double>(r.X + r.Width)); bottom = std::max(bottom, static_cast<double>(r.Y + r.Height));
            }
            if (right > left && bottom > top) { ++matches; result.x = (left + right) / 2; result.y = (top + bottom) / 2; }
        }
        result.found = matches == 1;
        if (matches > 1) result.error = L"Có nhiều vị trí trùng tên tài khoản; chưa bấm vào game.";
    } catch (const winrt::hresult_error&) { result.error = L"Không đọc được chữ trong game bằng Windows OCR. Có thể bấm vào lại tài khoản bằng tay."; }
    catch (...) { result.error = L"Không nhận diện được nút vào lại tài khoản trong game."; }
    return result;
}
}
