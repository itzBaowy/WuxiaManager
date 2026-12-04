#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>

namespace bhl {
struct Account { std::wstring name, email, password; };
inline constexpr wchar_t RegistrationUrl[] = L"https://bathoangluc.online/tai-khoan.html#dang-ky";
inline constexpr wchar_t LoginUrl[] = L"https://bathoangluc.online/tai-khoan.html#dang-nhap";
inline constexpr wchar_t GameUrl[] = L"https://bathoangluc.online/play/";
inline constexpr size_t MaxAccounts = 10000;
void Clear(std::wstring& value);
std::wstring Validate(const Account& account);
std::vector<unsigned char> Encode(const std::vector<Account>& accounts);
std::vector<Account> Decode(const std::vector<unsigned char>& bytes);
std::vector<unsigned char> Protect(const std::vector<unsigned char>& plain);
std::vector<unsigned char> Unprotect(const std::vector<unsigned char>& cipher);
std::vector<Account> Load(const std::filesystem::path& file);
void Save(const std::filesystem::path& file, const std::vector<Account>& accounts);
std::wstring JsString(const std::wstring& value);
std::wstring JsonStringValue(const std::wstring& json);
std::wstring ErrorText(const std::exception& error);
std::wstring AccountKey(const std::wstring& name);
std::filesystem::path GameDataFolder(const std::filesystem::path& root, const std::wstring& name);
std::wstring GameWindowClass(const std::filesystem::path& root, const std::wstring& name);
std::wstring QuoteArgument(const std::wstring& value);
}
