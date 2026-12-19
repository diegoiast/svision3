// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/desktop.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shellapi.h>
#include <shlobj.h>
#include <windows.h>

namespace svision3::Desktop {

namespace fs = std::filesystem;

namespace {

auto failure(std::string error) -> Result { return {.ok = false, .error = std::move(error)}; }

auto success() -> Result { return {.ok = true, .error = {}}; }

auto to_wide(std::string_view text) -> std::wstring {
    if (text.empty()) {
        return {};
    }
    auto len =
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    auto result = std::wstring(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), len);
    return result;
}

auto to_utf8(std::wstring_view text) -> std::string {
    if (text.empty()) {
        return {};
    }
    auto len = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr,
                                   0, nullptr, nullptr);
    auto result = std::string(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), len,
                        nullptr, nullptr);
    return result;
}

auto last_error_text() -> std::string {
    auto code = GetLastError();
    wchar_t *buffer = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                       FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, code, 0, reinterpret_cast<wchar_t *>(&buffer), 0, nullptr);
    auto text = buffer ? to_utf8(buffer) : std::string("error ") + std::to_string(code);
    if (buffer) {
        LocalFree(buffer);
    }
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
        text.pop_back();
    }
    return text;
}

// ShellExecuteW reports failure as a value of 32 or less.
auto shell_execute(wchar_t const *verb, std::wstring const &target,
                   std::wstring const &parameters = {}) -> bool {
    auto result =
        ShellExecuteW(nullptr, verb, target.c_str(),
                      parameters.empty() ? nullptr : parameters.c_str(), nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(result) > 32;
}

} // namespace

auto open(fs::path const &path) -> Result {
    if (shell_execute(L"open", path.wstring())) {
        return success();
    }
    return failure(last_error_text());
}

auto open_url(std::string_view url) -> Result {
    if (shell_execute(L"open", to_wide(url))) {
        return success();
    }
    return failure(last_error_text());
}

auto edit(fs::path const &path) -> Result {
    // Most file types have no "edit" verb; those fall back to their open action.
    if (shell_execute(L"edit", path.wstring())) {
        return success();
    }
    return open(path);
}

// Quotes one argument the way CommandLineToArgvW / the MSVC runtime parse it
// back: backslashes are literal unless they precede a quote.
static auto quote_argument(std::wstring const &arg) -> std::wstring {
    if (!arg.empty() && arg.find_first_of(L" \t\"") == std::wstring::npos) {
        return arg;
    }
    auto out = std::wstring{L"\""};
    auto backslashes = size_t{0};
    for (auto c : arg) {
        if (c == L'\\') {
            backslashes++;
            continue;
        }
        if (c == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
        } else {
            out.append(backslashes, L'\\');
        }
        backslashes = 0;
        out.push_back(c);
    }
    out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

auto launch(std::vector<std::string> const &args) -> Result {
    if (args.empty()) {
        return failure("nothing to run");
    }
    auto command_line = std::wstring{};
    for (auto const &arg : args) {
        if (!command_line.empty()) {
            command_line.push_back(L' ');
        }
        command_line += quote_argument(to_wide(arg));
    }
    auto startup = STARTUPINFOW{};
    startup.cb = sizeof(startup);
    auto process = PROCESS_INFORMATION{};
    // CreateProcessW may write into the command line buffer, so it must be mutable.
    if (!CreateProcessW(nullptr, command_line.data(), nullptr, nullptr, FALSE,
                        DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &startup,
                        &process)) {
        return failure(args.front() + ": " + last_error_text());
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return success();
}

auto reveal(fs::path const &path) -> Result {
    auto parameters = L"/select,\"" + fs::absolute(path).wstring() + L"\"";
    if (shell_execute(L"open", L"explorer.exe", parameters)) {
        return success();
    }
    return failure(last_error_text());
}

auto move_to_trash(fs::path const &path) -> Result {
    auto absolute = fs::absolute(path);
    // The recycle bin only exists on local drives: on a network share,
    // FOF_ALLOWUNDO silently deletes for good, which this API promises not to do.
    auto root = absolute.root_path().wstring();
    if (GetDriveTypeW(root.c_str()) == DRIVE_REMOTE) {
        return failure("network drives have no recycle bin");
    }

    // SHFileOperationW takes a list of paths, each NUL-terminated, ended by an
    // extra NUL.
    auto from = absolute.wstring();
    from.push_back(L'\0');
    from.push_back(L'\0');

    auto op = SHFILEOPSTRUCTW{};
    op.wFunc = FO_DELETE;
    op.pFrom = from.c_str();
    // FOF_WANTNUKEWARNING: if the item can't go to the recycle bin (too big,
    // bin disabled), Windows asks before deleting it permanently.
    op.fFlags =
        FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT | FOF_WANTNUKEWARNING;
    auto rc = SHFileOperationW(&op);
    if (rc != 0) {
        return failure("could not move " + to_utf8(absolute.wstring()) +
                       " to the recycle bin (error " + std::to_string(rc) + ")");
    }
    if (op.fAnyOperationsAborted) {
        return failure("moving " + to_utf8(absolute.wstring()) +
                       " to the recycle bin was cancelled");
    }
    return success();
}

static auto known_folder(REFKNOWNFOLDERID id) -> fs::path {
    PWSTR path = nullptr;
    auto result = fs::path{};
    if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_DEFAULT, nullptr, &path)) && path) {
        result = fs::path(path);
    }
    CoTaskMemFree(path);
    return result;
}

auto home_dir() -> fs::path { return known_folder(FOLDERID_Profile); }

auto config_dir() -> fs::path { return known_folder(FOLDERID_RoamingAppData); }

auto is_hidden(fs::path const &path) -> bool {
    auto attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_HIDDEN);
}

auto volumes() -> std::vector<Volume> {
    auto result = std::vector<Volume>{};
    wchar_t system_dir[MAX_PATH] = {};
    GetSystemWindowsDirectoryW(system_dir, MAX_PATH);
    auto system_drive = system_dir[0];

    auto drives = GetLogicalDrives();
    for (auto i = 0; i < 26; i++) {
        if (!(drives & (1u << i))) {
            continue;
        }
        auto letter = static_cast<wchar_t>(L'A' + i);
        auto root = std::wstring{letter, L':', L'\\'};
        auto type = GetDriveTypeW(root.c_str());
        if (type == DRIVE_UNKNOWN || type == DRIVE_NO_ROOT_DIR) {
            continue;
        }
        wchar_t name[MAX_PATH + 1] = {};
        auto has_label = GetVolumeInformationW(root.c_str(), name, MAX_PATH + 1, nullptr, nullptr,
                                               nullptr, nullptr, 0) &&
                         name[0] != L'\0';
        auto drive = to_utf8(std::wstring{letter, L':'});
        auto volume = Volume{
            .path = to_utf8(root),
            .label = has_label ? to_utf8(name) + " (" + drive + ")" : drive,
            .removable = type == DRIVE_REMOVABLE || type == DRIVE_CDROM,
        };
        if (letter == system_drive) {
            result.insert(result.begin(), std::move(volume));
        } else {
            result.push_back(std::move(volume));
        }
    }
    return result;
}

} // namespace svision3::Desktop
