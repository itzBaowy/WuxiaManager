#include "core.h"
#include <wincrypt.h>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <cwctype>
#include <sstream>

namespace bhl {
std::wstring AccountKey(const std::wstring& name) {
    if (name.size() < 3 || name.size() > 20) throw std::runtime_error("Invalid account name for game profile.");
    std::wstring key;
    for (wchar_t c : name) {
        if (!((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'_'))
            throw std::runtime_error("Invalid account name for game profile.");
        key += c >= L'A' && c <= L'Z' ? c + (L'a' - L'A') : c;
    }
    return key;
}
std::filesystem::path GameDataFolder(const std::filesystem::path& root, const std::wstring& name) {
    return root / L"GameProfiles" / AccountKey(name);
}
std::wstring GameWindowClass(const std::filesystem::path& root, const std::wstring& name) {
    auto path = std::filesystem::absolute(GameDataFolder(root,name)).lexically_normal().wstring();
    uint64_t hash = 14695981039346656037ull;
    for (wchar_t c : path) {
        if (c == L'/') c = L'\\';
        c = static_cast<wchar_t>(towlower(c));
        hash ^= static_cast<unsigned>(c) & 255u; hash *= 1099511628211ull;
        hash ^= static_cast<unsigned>(c) >> 8; hash *= 1099511628211ull;
    }
    std::wostringstream result; result << L"BatHoangGame_" << std::hex << hash;
    return result.str();
}
std::wstring QuoteArgument(const std::wstring& value) {
    std::wstring result = L"\"";
    size_t slashes = 0;
    for (wchar_t c : value) {
        if (c == L'\\') { ++slashes; continue; }
        result.append(c == L'"' ? slashes * 2 + 1 : slashes,L'\\');
        result += c; slashes = 0;
    }
    result.append(slashes * 2,L'\\');
    return result + L"\"";
}
void Clear(std::wstring& value) {
    if (!value.empty()) SecureZeroMemory(value.data(), value.size() * sizeof(wchar_t));
    value.clear();
}
static void Wipe(std::vector<unsigned char>& bytes) {
    if (!bytes.empty()) SecureZeroMemory(bytes.data(), bytes.size());
}
std::wstring Validate(const Account& a) {
    if (a.name.find(L'\0') != std::wstring::npos || a.email.find(L'\0') != std::wstring::npos || a.password.find(L'\0') != std::wstring::npos)
        return L"Thông tin chứa ký tự không hợp lệ.";
    if (a.name.size() < 3 || a.name.size() > 20 || !std::all_of(a.name.begin(), a.name.end(), [](wchar_t c) {
        return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'_';
    })) return L"Tên tài khoản cần 3–20 ký tự chữ, số hoặc _.";
    if (a.password.size() < 8 || a.password.size() > 1024) return L"Mật khẩu cần 8–1024 ký tự.";
    if (a.email.size() > 254 || a.email.find_first_of(L"\r\n\t ") != std::wstring::npos)
        return L"Email không hợp lệ.";
    if (!a.email.empty()) {
        auto at = a.email.find(L'@');
        if (at == 0 || at == std::wstring::npos || at + 1 == a.email.size() || a.email.find(L'@', at + 1) != std::wstring::npos)
            return L"Email không hợp lệ; có thể để trống.";
    }
    return {};
}
static void Put32(std::vector<unsigned char>& out, uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) out.push_back(static_cast<unsigned char>(value >> shift));
}
std::vector<unsigned char> Encode(const std::vector<Account>& accounts) {
    if (accounts.size() > MaxAccounts) throw std::runtime_error("Too many records.");
    std::vector<unsigned char> out{'B', 'H', 'M', '1'};
    Put32(out, static_cast<uint32_t>(accounts.size()));
    for (const auto& a : accounts) {
        if (!Validate(a).empty()) throw std::runtime_error("Invalid account record.");
        for (const auto* text : {&a.name, &a.email, &a.password}) {
            Put32(out, static_cast<uint32_t>(text->size()));
            for (wchar_t c : *text) { out.push_back(static_cast<unsigned char>(c)); out.push_back(static_cast<unsigned char>(c >> 8)); }
        }
    }
    return out;
}
std::vector<Account> Decode(const std::vector<unsigned char>& bytes) {
    if (bytes.size() < 8 || !std::equal(bytes.begin(), bytes.begin() + 4, "BHM1")) throw std::runtime_error("Invalid vault header.");
    size_t pos = 4;
    auto get32 = [&]() {
        if (bytes.size() - pos < 4) throw std::runtime_error("Truncated vault.");
        uint32_t result = 0;
        for (int shift = 0; shift < 32; shift += 8) result |= static_cast<uint32_t>(bytes[pos++]) << shift;
        return result;
    };
    auto getText = [&]() {
        auto size = get32();
        if (size > 1024 || size > (bytes.size() - pos) / 2) throw std::runtime_error("Invalid vault string length.");
        std::wstring result;
        result.reserve(size);
        for (uint32_t i = 0; i < size; ++i) {
            auto c = static_cast<wchar_t>(bytes[pos] | (static_cast<unsigned>(bytes[pos + 1]) << 8));
            pos += 2;
            if (!c) throw std::runtime_error("Null in vault field.");
            result.push_back(c);
        }
        return result;
    };
    auto count = get32();
    if (count > MaxAccounts || count > (bytes.size() - pos) / 12) throw std::runtime_error("Invalid vault record count.");
    std::vector<Account> accounts;
    accounts.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        Account a{getText(), getText(), getText()};
        if (!Validate(a).empty()) throw std::runtime_error("Invalid account data in vault.");
        accounts.push_back(std::move(a));
    }
    if (pos != bytes.size()) throw std::runtime_error("Unexpected trailing vault data.");
    return accounts;
}
static std::vector<unsigned char> Crypt(const std::vector<unsigned char>& bytes, bool decrypt) {
    if (bytes.size() > MAXDWORD) throw std::runtime_error("Vault too large.");
    DATA_BLOB in{static_cast<DWORD>(bytes.size()), const_cast<BYTE*>(bytes.data())}, out{};
    BOOL ok = decrypt ? CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)
                      : CryptProtectData(&in, L"Bat Hoang Manager v1", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out);
    if (!ok) throw std::runtime_error(decrypt ? "DPAPI cannot decrypt this vault for the current Windows user." : "DPAPI encryption failed.");
    std::vector<unsigned char> result(out.pbData, out.pbData + out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return result;
}
std::vector<unsigned char> Protect(const std::vector<unsigned char>& bytes) { return Crypt(bytes, false); }
std::vector<unsigned char> Unprotect(const std::vector<unsigned char>& bytes) { return Crypt(bytes, true); }
std::vector<Account> Load(const std::filesystem::path& file) {
    if (!std::filesystem::exists(file)) return {};
    auto size = std::filesystem::file_size(file);
    if (size == 0 || size > 64 * 1024 * 1024) throw std::runtime_error("Invalid vault file size.");
    std::ifstream stream(file, std::ios::binary);
    std::vector<unsigned char> cipher(static_cast<size_t>(size));
    if (!stream.read(reinterpret_cast<char*>(cipher.data()), static_cast<std::streamsize>(cipher.size()))) throw std::runtime_error("Cannot read vault.");
    auto plain = Unprotect(cipher);
    try { auto accounts = Decode(plain); Wipe(plain); return accounts; }
    catch (...) { Wipe(plain); throw; }
}
void Save(const std::filesystem::path& file, const std::vector<Account>& accounts) {
    auto plain = Encode(accounts);
    std::vector<unsigned char> cipher;
    try { cipher = Protect(plain); Wipe(plain); } catch (...) { Wipe(plain); throw; }
    std::filesystem::create_directories(file.parent_path());
    auto temp = file; temp += L".tmp";
    HANDLE handle = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot create encrypted vault file.");
    DWORD written = 0;
    bool ok = WriteFile(handle, cipher.data(), static_cast<DWORD>(cipher.size()), &written, nullptr) && written == cipher.size();
    if (ok) ok = FlushFileBuffers(handle) != FALSE;
    CloseHandle(handle);
    if (!ok || !MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temp.c_str());
        throw std::runtime_error("Cannot commit encrypted vault; previous data was preserved.");
    }
}
std::wstring JsString(const std::wstring& value) {
    static constexpr wchar_t hex[] = L"0123456789abcdef";
    std::wstring result = L"\"";
    // Escape every UTF-16 code unit, including quotes, separators and surrogates.
    for (wchar_t c : value) {
        result += L"\\u";
        for (int shift = 12; shift >= 0; shift -= 4) result += hex[(static_cast<unsigned>(c) >> shift) & 15];
    }
    return result + L"\"";
}
std::wstring JsonStringValue(const std::wstring& json) {
    if (json.size() < 2 || json.front() != L'"' || json.back() != L'"') return L"Không đọc được phản hồi từ trang.";
    std::wstring result;
    for (size_t i = 1; i + 1 < json.size(); ++i) {
        wchar_t c = json[i];
        if (c != L'\\') { result += c; continue; }
        if (++i + 1 >= json.size()) return L"Phản hồi không hợp lệ.";
        switch (json[i]) {
        case L'"': result += L'"'; break; case L'\\': result += L'\\'; break;
        case L'/': result += L'/'; break; case L'n': result += L'\n'; break;
        case L'r': result += L'\r'; break; case L't': result += L'\t'; break;
        case L'b': result += L'\b'; break; case L'f': result += L'\f'; break;
        case L'u': {
            if (i + 4 >= json.size() - 1) return L"Phản hồi không hợp lệ.";
            unsigned value = 0;
            for (int n = 0; n < 4; ++n) {
                wchar_t h = json[++i];
                unsigned digit = h >= L'0' && h <= L'9' ? h - L'0' : h >= L'a' && h <= L'f' ? h - L'a' + 10 : h >= L'A' && h <= L'F' ? h - L'A' + 10 : 99;
                if (digit == 99) return L"Phản hồi không hợp lệ.";
                value = value * 16 + digit;
            }
            result += static_cast<wchar_t>(value); break;
        }
        default: return L"Phản hồi không hợp lệ.";
        }
    }
    return result;
}
std::wstring ErrorText(const std::exception& error) {
    auto text = error.what();
    int count = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    std::wstring result(static_cast<size_t>(std::max(1, count)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text, -1, result.data(), count);
    if (!result.empty() && result.back() == 0) result.pop_back();
    return result;
}
}
