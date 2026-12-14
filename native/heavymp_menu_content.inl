// One embedded native UI resource, mounted in the authenticated HeavyMP session.
// Does not use the player's mod folder or modify the game's base archives.
#include "heavymp_menu_archive.h"
bool nativeMenuMounted = false;
bool mountNativeMenu(Ptr engine) {
    if (nativeMenuMounted)
        return true;
    // Missing-vehicle protection first: it is required as early as the menu.
    if (!codeMatches(engine) || !mountNativeRecovery(engine))
        return false;
    wchar_t appdata[32768]{};
    const auto length = GetEnvironmentVariableW(L"APPDATA", appdata, 32768);
    if (!length || length >= 32768)
        return false;
    const auto root = std::wstring(appdata) + L"\\heavymp-launcher";
    if (!plainDirectory(root))
        return false;
    const auto directory = root + L"\\native-ui";
    CreateDirectoryW(directory.c_str(), nullptr);
    if (!plainDirectory(directory))
        return false;
    const auto hash = hex(nativeMenuZipHash);
    const auto path = directory + L"\\" + std::wstring(hash.begin(), hash.end()) + L".scs";
    HANDLE file =
        CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        const bool good = WriteFile(file, nativeMenuZip, sizeof(nativeMenuZip), &written, nullptr) &&
                          written == sizeof(nativeMenuZip);
        CloseHandle(file);
        if (!good) {
            DeleteFileW(path.c_str());
            return false;
        }
    } else if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    if (!regular(path))
        return false;
    file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                       FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER size{};
    std::array<unsigned char, 32> actual{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart != sizeof(nativeMenuZip) || !digest(file, actual) ||
        memcmp(actual.data(), nativeMenuZipHash, 32)) {
        CloseHandle(file);
        return false;
    }
    Ptr device = 0;
    const auto text = utf8(path);
    if (text.empty() || !openArchive(engine, text.c_str(), &device)) {
        CloseHandle(file);
        return false;
    }
    mountedDevices.push_back(device);
    if (!mountArchive(engine, device, 10000)) {
        CloseHandle(file);
        return false;
    }
    contentLocks.push_back(file); // Hold the immutable embedded package until exit.
    std::vector<unsigned char> bytes(nativeMenuFileSize);
    ULONGLONG actualSize = 0;
    ReadDiagnostics diagnostic{};
    const bool good =
        readVirtual(engine, "/ui/launchpad.sii", bytes.data(), bytes.size(), &actualSize, &diagnostic) &&
        bytesDigest(bytes, actual) && !memcmp(actual.data(), nativeMenuFileHash, 32);
    nativeMenuMounted = good;
    if (logger)
        logger(good ? SCS_LOG_TYPE_message : SCS_LOG_TYPE_warning,
               good ? "[HeavyMP UI] Stock ETS2 launchpad restored; functional menu resources mounted and VFS "
                      "verified."
                    : "[HeavyMP UI] Native menu resource verification failed; inspect the native UI resource "
                      "log.");
    return nativeMenuMounted;
}
