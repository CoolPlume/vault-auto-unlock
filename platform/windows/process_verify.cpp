#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION 0x0A000000
#endif

#include "platform/windows/process_verify.h"

#include <appmodel.h>
#include <softpub.h>
#include <tlhelp32.h>
#include <wincrypt.h>
#include <wintrust.h>

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cwchar>
#include <string_view>
#include <utility>
#include <vector>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "wintrust.lib")

namespace opa {
namespace {

constexpr wchar_t kExpectedPackageFamily[] =
    L"Agilebits.1Password_amwd9z03whsfe";
constexpr wchar_t kExpectedExecutableName[] = L"1Password.exe";
constexpr wchar_t kExpectedPublisherName[] = L"Agilebits";
constexpr DWORD kMaxSecondarySignatures = 64;

class UniqueHandle {
public:
    UniqueHandle() noexcept = default;
    explicit UniqueHandle(HANDLE handle) noexcept : handle_(handle) {}

    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;

    UniqueHandle(UniqueHandle&& other) noexcept
        : handle_(std::exchange(other.handle_, nullptr)) {}

    UniqueHandle& operator=(UniqueHandle&& other) noexcept {
        if (this != &other) {
            reset(std::exchange(other.handle_, nullptr));
        }
        return *this;
    }

    ~UniqueHandle() {
        reset();
    }

    HANDLE get() const noexcept {
        return handle_;
    }

    explicit operator bool() const noexcept {
        return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE;
    }

    void reset(HANDLE replacement = nullptr) noexcept {
        if (handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
        }
        handle_ = replacement;
    }

private:
    HANDLE handle_ = nullptr;
};

bool EqualOrdinalNoCase(std::wstring_view left,
                        std::wstring_view right) noexcept {
    if (left.size() > static_cast<std::size_t>(INT_MAX) ||
        right.size() > static_cast<std::size_t>(INT_MAX)) {
        return false;
    }

    return CompareStringOrdinal(
               left.data(),
               static_cast<int>(left.size()),
               right.data(),
               static_cast<int>(right.size()),
               TRUE) == CSTR_EQUAL;
}

bool HasPrefixOrdinalNoCase(std::wstring_view value,
                            std::wstring_view prefix) noexcept {
    return value.size() >= prefix.size() &&
           EqualOrdinalNoCase(value.substr(0, prefix.size()), prefix);
}

std::wstring StripExtendedPathPrefix(std::wstring path) {
    constexpr std::wstring_view kExtendedUncPrefix = LR"(\\?\UNC\)";
    constexpr std::wstring_view kExtendedPrefix = LR"(\\?\)";

    if (path.rfind(kExtendedUncPrefix, 0) == 0) {
        path.erase(0, kExtendedUncPrefix.size());
        path.insert(0, LR"(\\)");
    } else if (path.rfind(kExtendedPrefix, 0) == 0) {
        path.erase(0, kExtendedPrefix.size());
    }
    return path;
}

std::optional<std::wstring> NormalizeAbsolutePath(
    const std::wstring& input) {
    if (input.empty()) {
        return std::nullopt;
    }

    std::wstring unprefixed = StripExtendedPathPrefix(input);
    std::replace(unprefixed.begin(), unprefixed.end(), L'/', L'\\');

    const DWORD required =
        GetFullPathNameW(unprefixed.c_str(), 0, nullptr, nullptr);
    if (required == 0) {
        return std::nullopt;
    }

    std::vector<wchar_t> buffer(static_cast<std::size_t>(required) + 1u);
    const DWORD written = GetFullPathNameW(
        unprefixed.c_str(),
        static_cast<DWORD>(buffer.size()),
        buffer.data(),
        nullptr);
    if (written == 0 || written >= buffer.size()) {
        return std::nullopt;
    }

    std::wstring normalized(buffer.data(), written);
    std::replace(normalized.begin(), normalized.end(), L'/', L'\\');
    return StripExtendedPathPrefix(std::move(normalized));
}

std::optional<std::wstring> GetFinalPath(HANDLE handle) {
    const DWORD flags = FILE_NAME_NORMALIZED | VOLUME_NAME_DOS;
    const DWORD required =
        GetFinalPathNameByHandleW(handle, nullptr, 0, flags);
    if (required == 0) {
        return std::nullopt;
    }

    std::vector<wchar_t> buffer(static_cast<std::size_t>(required) + 1u);
    const DWORD written = GetFinalPathNameByHandleW(
        handle,
        buffer.data(),
        static_cast<DWORD>(buffer.size()),
        flags);
    if (written == 0 || written >= buffer.size()) {
        return std::nullopt;
    }

    return NormalizeAbsolutePath(std::wstring(buffer.data(), written));
}

std::optional<std::wstring> ResolveExistingPath(
    const std::wstring& path,
    bool directory) {
    const DWORD attributes =
        directory ? FILE_FLAG_BACKUP_SEMANTICS : FILE_ATTRIBUTE_NORMAL;
    UniqueHandle handle(CreateFileW(
        path.c_str(),
        FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        attributes,
        nullptr));
    if (!handle) {
        return std::nullopt;
    }

    return GetFinalPath(handle.get());
}

std::wstring_view BaseName(std::wstring_view path) noexcept {
    const std::size_t separator = path.find_last_of(L"\\/");
    return separator == std::wstring_view::npos
               ? path
               : path.substr(separator + 1u);
}

std::wstring TrimDirectorySeparators(std::wstring path) {
    while (path.size() > 3u &&
           (path.back() == L'\\' || path.back() == L'/')) {
        path.pop_back();
    }
    return path;
}

bool IsPathInsideDirectory(const std::wstring& candidate,
                           const std::wstring& directory) {
    const std::wstring root = TrimDirectorySeparators(directory);
    if (candidate.size() <= root.size() ||
        !HasPrefixOrdinalNoCase(candidate, root)) {
        return false;
    }

    return candidate[root.size()] == L'\\' ||
           candidate[root.size()] == L'/';
}

std::optional<std::vector<BYTE>> GetTokenUserSid(HANDLE process) {
    HANDLE rawToken = nullptr;
    if (!OpenProcessToken(process, TOKEN_QUERY, &rawToken)) {
        return std::nullopt;
    }
    UniqueHandle token(rawToken);

    DWORD required = 0;
    if (GetTokenInformation(
            token.get(), TokenUser, nullptr, 0, &required) ||
        GetLastError() != ERROR_INSUFFICIENT_BUFFER ||
        required < sizeof(TOKEN_USER)) {
        return std::nullopt;
    }

    std::vector<BYTE> tokenBuffer(required);
    if (!GetTokenInformation(
            token.get(),
            TokenUser,
            tokenBuffer.data(),
            static_cast<DWORD>(tokenBuffer.size()),
            &required)) {
        return std::nullopt;
    }

    const auto* tokenUser =
        reinterpret_cast<const TOKEN_USER*>(tokenBuffer.data());
    if (tokenUser->User.Sid == nullptr ||
        !IsValidSid(tokenUser->User.Sid)) {
        return std::nullopt;
    }

    const DWORD sidLength = GetLengthSid(tokenUser->User.Sid);
    if (sidLength == 0) {
        return std::nullopt;
    }

    std::vector<BYTE> sid(sidLength);
    if (!CopySid(
            static_cast<DWORD>(sid.size()),
            sid.data(),
            tokenUser->User.Sid)) {
        return std::nullopt;
    }
    return sid;
}

bool IsCurrentUserProcess(HANDLE process) {
    const auto candidateSid = GetTokenUserSid(process);
    const auto currentSid = GetTokenUserSid(GetCurrentProcess());
    return candidateSid.has_value() &&
           currentSid.has_value() &&
           EqualSid(
               const_cast<BYTE*>(candidateSid->data()),
               const_cast<BYTE*>(currentSid->data())) != FALSE;
}

std::optional<std::wstring> GetPackageFamily(HANDLE process) {
    UINT32 length = 0;
    const LONG first =
        GetPackageFamilyName(process, &length, nullptr);
    if (first != ERROR_INSUFFICIENT_BUFFER || length == 0) {
        return std::nullopt;
    }

    std::vector<wchar_t> buffer(length);
    if (GetPackageFamilyName(process, &length, buffer.data()) !=
        ERROR_SUCCESS) {
        return std::nullopt;
    }
    return std::wstring(buffer.data());
}

std::optional<std::wstring> GetPackageFullNameForProcess(
    HANDLE process) {
    UINT32 length = 0;
    const LONG first = GetPackageFullName(process, &length, nullptr);
    if (first != ERROR_INSUFFICIENT_BUFFER || length == 0) {
        return std::nullopt;
    }

    std::vector<wchar_t> buffer(length);
    if (GetPackageFullName(process, &length, buffer.data()) !=
        ERROR_SUCCESS) {
        return std::nullopt;
    }
    return std::wstring(buffer.data());
}

std::optional<std::wstring> GetPackageInstallPath(
    const std::wstring& packageFullName) {
    UINT32 length = 0;
    const LONG first = GetPackagePathByFullName(
        packageFullName.c_str(), &length, nullptr);
    if (first != ERROR_INSUFFICIENT_BUFFER || length == 0) {
        return std::nullopt;
    }

    std::vector<wchar_t> buffer(length);
    if (GetPackagePathByFullName(
            packageFullName.c_str(),
            &length,
            buffer.data()) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    return std::wstring(buffer.data());
}

std::optional<std::wstring> GetProcessImagePath(HANDLE process) {
    std::vector<wchar_t> buffer(32768u);
    DWORD length = static_cast<DWORD>(buffer.size());
    if (!QueryFullProcessImageNameW(
            process, 0, buffer.data(), &length) ||
        length == 0) {
        return std::nullopt;
    }
    return std::wstring(buffer.data(), length);
}

std::optional<std::wstring> RdnValue(
    PCERT_NAME_INFO subject,
    const char* objectIdentifier) {
    if (subject == nullptr ||
        objectIdentifier == nullptr) {
        return std::nullopt;
    }

    const PCERT_RDN_ATTR attribute = CertFindRDNAttr(
        objectIdentifier, subject);
    if (attribute == nullptr) {
        return std::nullopt;
    }

    const DWORD required = CertRDNValueToStrW(
        attribute->dwValueType,
        &attribute->Value,
        nullptr,
        0);
    if (required <= 1) {
        return std::nullopt;
    }

    std::vector<wchar_t> buffer(required);
    const DWORD written = CertRDNValueToStrW(
        attribute->dwValueType,
        &attribute->Value,
        buffer.data(),
        static_cast<DWORD>(buffer.size()));
    if (written <= 1 || written > buffer.size()) {
        return std::nullopt;
    }

    return std::wstring(buffer.data(), written - 1u);
}

bool CertificateHasExpectedPublisher(PCCERT_CONTEXT certificate) {
    if (certificate == nullptr ||
        certificate->pCertInfo == nullptr) {
        return false;
    }

    void* decodedSubject = nullptr;
    DWORD decodedSize = 0;
    if (!CryptDecodeObjectEx(
            X509_ASN_ENCODING,
            X509_NAME,
            certificate->pCertInfo->Subject.pbData,
            certificate->pCertInfo->Subject.cbData,
            CRYPT_DECODE_ALLOC_FLAG,
            nullptr,
            &decodedSubject,
            &decodedSize) ||
        decodedSubject == nullptr) {
        return false;
    }

    auto* subject =
        static_cast<PCERT_NAME_INFO>(decodedSubject);
    const auto commonName = RdnValue(subject, szOID_COMMON_NAME);
    const auto organization =
        RdnValue(subject, szOID_ORGANIZATION_NAME);
    LocalFree(decodedSubject);

    return commonName.has_value() &&
           organization.has_value() &&
           EqualOrdinalNoCase(*commonName, kExpectedPublisherName) &&
           EqualOrdinalNoCase(*organization, kExpectedPublisherName);
}

using GetProviderDataFunction =
    CRYPT_PROVIDER_DATA*(WINAPI*)(HANDLE);
using GetProviderSignerFunction =
    CRYPT_PROVIDER_SGNR*(WINAPI*)(
        CRYPT_PROVIDER_DATA*, DWORD, BOOL, DWORD);
using GetProviderCertificateFunction =
    CRYPT_PROVIDER_CERT*(WINAPI*)(CRYPT_PROVIDER_SGNR*, DWORD);

bool VerifiedStateHasExpectedPublisher(HANDLE stateData) {
    if (stateData == nullptr) {
        return false;
    }

    const HMODULE wintrust = GetModuleHandleW(L"wintrust.dll");
    if (wintrust == nullptr) {
        return false;
    }

    const auto getProviderData =
        reinterpret_cast<GetProviderDataFunction>(
            GetProcAddress(
                wintrust, "WTHelperProvDataFromStateData"));
    const auto getProviderSigner =
        reinterpret_cast<GetProviderSignerFunction>(
            GetProcAddress(
                wintrust, "WTHelperGetProvSignerFromChain"));
    const auto getProviderCertificate =
        reinterpret_cast<GetProviderCertificateFunction>(
            GetProcAddress(
                wintrust, "WTHelperGetProvCertFromChain"));
    if (getProviderData == nullptr ||
        getProviderSigner == nullptr ||
        getProviderCertificate == nullptr) {
        return false;
    }

    CRYPT_PROVIDER_DATA* const providerData =
        getProviderData(stateData);
    if (providerData == nullptr) {
        return false;
    }

    CRYPT_PROVIDER_SGNR* const signer =
        getProviderSigner(providerData, 0, FALSE, 0);
    if (signer == nullptr) {
        return false;
    }

    CRYPT_PROVIDER_CERT* const providerCertificate =
        getProviderCertificate(signer, 0);
    if (providerCertificate == nullptr) {
        return false;
    }

    PCCERT_CONTEXT certificate = providerCertificate->pCert;
    if (providerCertificate->pChainElement != nullptr &&
        providerCertificate->pChainElement->pCertContext != nullptr) {
        certificate =
            providerCertificate->pChainElement->pCertContext;
    }

    return CertificateHasExpectedPublisher(certificate);
}

struct SignatureAttempt {
    bool trustedExpectedPublisher = false;
    DWORD secondarySignatureCount = 0;
};

SignatureAttempt VerifySignatureIndex(
    HANDLE file,
    const std::wstring& filePath,
    DWORD signatureIndex,
    bool requestSecondaryCount) {
    WINTRUST_FILE_INFO fileInfo{};
    fileInfo.cbStruct = sizeof(fileInfo);
    fileInfo.pcwszFilePath = filePath.c_str();
    fileInfo.hFile = file;

    WINTRUST_SIGNATURE_SETTINGS signatureSettings{};
    signatureSettings.cbStruct = sizeof(signatureSettings);
    signatureSettings.dwIndex = signatureIndex;
    signatureSettings.dwFlags = WSS_VERIFY_SPECIFIC;
    if (requestSecondaryCount) {
        signatureSettings.dwFlags |= WSS_GET_SECONDARY_SIG_COUNT;
    }

    WINTRUST_DATA trustData{};
    trustData.cbStruct = sizeof(trustData);
    trustData.dwUIChoice = WTD_UI_NONE;
    trustData.fdwRevocationChecks = WTD_REVOKE_NONE;
    trustData.dwUnionChoice = WTD_CHOICE_FILE;
    trustData.pFile = &fileInfo;
    trustData.dwStateAction = WTD_STATEACTION_VERIFY;
    trustData.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;
    trustData.dwUIContext = WTD_UICONTEXT_EXECUTE;
    trustData.pSignatureSettings = &signatureSettings;

    GUID policy = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    const LONG verification = WinVerifyTrust(
        static_cast<HWND>(INVALID_HANDLE_VALUE),
        &policy,
        &trustData);

    SignatureAttempt result;
    if (requestSecondaryCount) {
        result.secondarySignatureCount =
            signatureSettings.cSecondarySigs;
    }
    if (verification == ERROR_SUCCESS) {
        result.trustedExpectedPublisher =
            VerifiedStateHasExpectedPublisher(
                trustData.hWVTStateData);
    }

    trustData.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(
        static_cast<HWND>(INVALID_HANDLE_VALUE),
        &policy,
        &trustData);
    return result;
}

bool VerifyEmbeddedSignatureAndPublisher(
    const std::wstring& filePath) {
    UniqueHandle file(CreateFileW(
        filePath.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr));
    if (!file) {
        return false;
    }

    const SignatureAttempt primary =
        VerifySignatureIndex(file.get(), filePath, 0, true);
    if (primary.trustedExpectedPublisher) {
        return true;
    }

    const DWORD secondaryCount = std::min(
        primary.secondarySignatureCount,
        kMaxSecondarySignatures);
    for (DWORD index = 1; index <= secondaryCount; ++index) {
        if (VerifySignatureIndex(
                file.get(), filePath, index, false)
                .trustedExpectedPublisher) {
            return true;
        }
    }
    return false;
}

}  // namespace

std::optional<VerifiedProcess> VerifyProcess(DWORD pid) {
    if (pid == 0) {
        return std::nullopt;
    }

    DWORD currentSession = 0;
    DWORD candidateSession = 0;
    if (!ProcessIdToSessionId(
            GetCurrentProcessId(), &currentSession) ||
        !ProcessIdToSessionId(pid, &candidateSession) ||
        currentSession != candidateSession) {
        return std::nullopt;
    }

    UniqueHandle process(OpenProcess(
        PROCESS_QUERY_LIMITED_INFORMATION,
        FALSE,
        pid));
    if (!process) {
        return std::nullopt;
    }

    if (!IsCurrentUserProcess(process.get())) {
        return std::nullopt;
    }

    const auto family = GetPackageFamily(process.get());
    if (!family.has_value() ||
        *family != kExpectedPackageFamily) {
        return std::nullopt;
    }

    const auto packageFullName =
        GetPackageFullNameForProcess(process.get());
    const auto packagePathRaw = packageFullName.has_value()
        ? GetPackageInstallPath(*packageFullName)
        : std::nullopt;
    const auto imagePathRaw = GetProcessImagePath(process.get());
    if (!packageFullName.has_value() ||
        !packagePathRaw.has_value() ||
        !imagePathRaw.has_value()) {
        return std::nullopt;
    }

    const auto packagePath =
        NormalizeAbsolutePath(*packagePathRaw);
    const auto imagePath = NormalizeAbsolutePath(*imagePathRaw);
    if (!packagePath.has_value() ||
        !imagePath.has_value() ||
        !EqualOrdinalNoCase(
            BaseName(*imagePath), kExpectedExecutableName) ||
        !IsPathInsideDirectory(*imagePath, *packagePath)) {
        return std::nullopt;
    }

    // Resolve both objects through handles as a second boundary check. This
    // prevents a reparse point from turning a lexical package-path match into
    // verification of a file outside the installed package.
    const auto finalPackagePath =
        ResolveExistingPath(*packagePath, true);
    const auto finalImagePath =
        ResolveExistingPath(*imagePath, false);
    if (!finalPackagePath.has_value() ||
        !finalImagePath.has_value() ||
        !EqualOrdinalNoCase(
            BaseName(*finalImagePath), kExpectedExecutableName) ||
        !IsPathInsideDirectory(
            *finalImagePath, *finalPackagePath)) {
        return std::nullopt;
    }

    // Verify every candidate on every call. The trust state used to obtain
    // the leaf signer certificate is the same state that returned success.
    if (!VerifyEmbeddedSignatureAndPublisher(*imagePath)) {
        return std::nullopt;
    }

    std::wstring storedPackagePath =
        TrimDirectorySeparators(*packagePath);
    storedPackagePath.push_back(L'\\');

    VerifiedProcess verified;
    verified.processId = pid;
    verified.imagePath = *imagePath;
    verified.packagePath = std::move(storedPackagePath);
    verified.packageFullName = *packageFullName;
    return verified;
}

std::unordered_map<DWORD, VerifiedProcess> GetVerifiedProcesses() {
    std::unordered_map<DWORD, VerifiedProcess> result;

    UniqueHandle snapshot(
        CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snapshot) {
        return result;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (!Process32FirstW(snapshot.get(), &entry)) {
        return result;
    }

    do {
        if (!EqualOrdinalNoCase(
                entry.szExeFile, kExpectedExecutableName)) {
            continue;
        }

        auto verified = VerifyProcess(entry.th32ProcessID);
        if (verified.has_value()) {
            result.emplace(
                verified->processId, std::move(*verified));
        }
    } while (Process32NextW(snapshot.get(), &entry));

    return result;
}

}  // namespace opa
