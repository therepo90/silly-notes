// Windows PrivateFolder: the only file with ACL calls.

#include "platform/PrivateFolder.h"

#include <QDir>

#include <array>
#include <memory>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// After windows.h:
#include <aclapi.h>
#include <sddl.h>

namespace {

QString lastError(const QString& what, DWORD code) {
    return QStringLiteral("%1 failed (Windows error %2)").arg(what).arg(code);
}

struct LocalFreeDeleter {
    void operator()(void* memory) const { LocalFree(memory); }
};

// The SID of the user this process runs as, copied out of the process token.
std::vector<BYTE> userSidBytes(QString& error) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        error = lastError(QStringLiteral("OpenProcessToken"), GetLastError());
        return {};
    }
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    std::vector<BYTE> buffer(size);
    std::vector<BYTE> sid;
    if (GetTokenInformation(token, TokenUser, buffer.data(), size, &size)) {
        const auto* user = reinterpret_cast<const TOKEN_USER*>(buffer.data());
        const DWORD sidLength = GetLengthSid(user->User.Sid);
        sid.resize(sidLength);
        CopySid(sidLength, sid.data(), user->User.Sid);
    } else {
        error = lastError(QStringLiteral("GetTokenInformation"), GetLastError());
    }
    CloseHandle(token);
    return sid;
}

QString sidText(PSID sid) {
    LPWSTR raw = nullptr;
    if (!ConvertSidToStringSidW(sid, &raw)) {
        return {};
    }
    const std::unique_ptr<wchar_t, LocalFreeDeleter> text(raw);
    return QString::fromWCharArray(text.get());
}

} // namespace

QString PrivateFolder::currentUserSid() {
    QString error;
    std::vector<BYTE> sid = userSidBytes(error);
    return sid.empty() ? QString() : sidText(sid.data());
}

QStringList PrivateFolder::grantedSids(const QString& path) {
    std::wstring native = QDir::toNativeSeparators(path).toStdWString();
    PACL acl = nullptr;
    PSECURITY_DESCRIPTOR rawDescriptor = nullptr;
    if (GetNamedSecurityInfoW(native.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &acl,
                              nullptr, &rawDescriptor) != ERROR_SUCCESS) {
        return {};
    }
    const std::unique_ptr<void, LocalFreeDeleter> descriptor(rawDescriptor);
    QStringList sids;
    for (DWORD i = 0; acl != nullptr && i < acl->AceCount; ++i) {
        void* ace = nullptr;
        if (GetAce(acl, i, &ace) && static_cast<const ACE_HEADER*>(ace)->AceType == ACCESS_ALLOWED_ACE_TYPE) {
            const QString sid = sidText(&static_cast<ACCESS_ALLOWED_ACE*>(ace)->SidStart);
            if (!sids.contains(sid)) {
                sids.append(sid);
            }
        }
    }
    sids.sort();
    return sids;
}

QString PrivateFolder::ensure(const QString& path) {
    if (!QDir().mkpath(path)) {
        return QStringLiteral("Cannot create %1").arg(path);
    }
    QString error;
    std::vector<BYTE> user = userSidBytes(error);
    if (user.empty()) {
        return error;
    }
    std::array<BYTE, SECURITY_MAX_SID_SIZE> system{};
    DWORD systemSize = static_cast<DWORD>(system.size());
    if (!CreateWellKnownSid(WinLocalSystemSid, nullptr, system.data(), &systemSize)) {
        return lastError(QStringLiteral("CreateWellKnownSid"), GetLastError());
    }

    std::array<EXPLICIT_ACCESSW, 2> access{};
    const std::array<PSID, 2> sids{user.data(), system.data()};
    for (size_t i = 0; i < access.size(); ++i) {
        access[i].grfAccessPermissions = GENERIC_ALL;
        access[i].grfAccessMode = SET_ACCESS;
        access[i].grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
        access[i].Trustee.TrusteeForm = TRUSTEE_IS_SID;
        access[i].Trustee.TrusteeType = TRUSTEE_IS_USER;
        access[i].Trustee.ptstrName = static_cast<LPWSTR>(sids[i]);
    }
    PACL rawAcl = nullptr;
    const DWORD built = SetEntriesInAclW(static_cast<ULONG>(access.size()), access.data(), nullptr, &rawAcl);
    if (built != ERROR_SUCCESS) {
        return lastError(QStringLiteral("SetEntriesInAcl"), built);
    }
    const std::unique_ptr<ACL, LocalFreeDeleter> acl(rawAcl);

    // PROTECTED: no permissions inherited from the parent (e.g. Administrators or Users on a shared folder).
    // Windows applies the inheritable entries to the files and folders already inside.
    std::wstring native = QDir::toNativeSeparators(path).toStdWString();
    const DWORD applied =
        SetNamedSecurityInfoW(native.data(), SE_FILE_OBJECT,
                              DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr,
                              acl.get(), nullptr);
    if (applied != ERROR_SUCCESS) {
        return lastError(QStringLiteral("SetNamedSecurityInfo"), applied);
    }
    return {};
}
