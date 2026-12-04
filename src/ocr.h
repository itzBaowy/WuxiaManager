#pragma once
#include <string>
#include <vector>
namespace bhl {
struct ResumeButton {
    bool found = false;
    bool characterSelection = false;
    double x = 0, y = 0;
    unsigned imageWidth = 0, imageHeight = 0;
    std::wstring error;
    std::wstring observations;
};
std::wstring NormalizeUiText(const std::wstring& text);
bool MatchesResumeAccount(const std::wstring& text, const std::wstring& account);
bool MatchesCharacterSelection(const std::vector<std::wstring>& lines);
ResumeButton FindResumeButton(std::vector<unsigned char> png, const std::wstring& account);
}
