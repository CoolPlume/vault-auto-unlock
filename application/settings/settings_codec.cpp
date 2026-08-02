#include "application/settings/settings_codec.h"

#include <algorithm>
#include <charconv>
#include <set>
#include <sstream>
#include <string>
#include <system_error>

namespace opa::application
{
namespace
{

[[nodiscard]] std::string_view TrimAscii(std::string_view value) noexcept
{
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t'))
    {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t'))
    {
        value.remove_suffix(1);
    }
    return value;
}

[[nodiscard]] std::string LowerAscii(const std::string_view value)
{
    std::string lower(value);
    std::ranges::transform(lower, lower.begin(), [](const unsigned char character) {
        if (character >= 'A' && character <= 'Z')
        {
            return static_cast<char>(character - 'A' + 'a');
        }
        return static_cast<char>(character);
    });
    return lower;
}

[[nodiscard]] bool ParseBool(const std::string_view value, bool& output)
{
    const std::string lower = LowerAscii(TrimAscii(value));
    if (lower == "true" || lower == "1" || lower == "yes")
    {
        output = true;
        return true;
    }
    if (lower == "false" || lower == "0" || lower == "no")
    {
        output = false;
        return true;
    }
    return false;
}

[[nodiscard]] bool ParseInt(const std::string_view value, int& output) noexcept
{
    const std::string_view trimmed = TrimAscii(value);
    if (trimmed.empty())
    {
        return false;
    }

    int parsed = 0;
    const auto parsedResult =
        std::from_chars(trimmed.data(), trimmed.data() + trimmed.size(), parsed);
    if (parsedResult.ec != std::errc() ||
        parsedResult.ptr != trimmed.data() + trimmed.size())
    {
        return false;
    }
    output = parsed;
    return true;
}

[[nodiscard]] bool ParseClosePreference(const std::string_view value,
                                        domain::ClosePreference& output)
{
    const std::string lower = LowerAscii(TrimAscii(value));
    if (lower == "ask")
    {
        output = domain::ClosePreference::Ask;
        return true;
    }
    if (lower == "exit")
    {
        output = domain::ClosePreference::Exit;
        return true;
    }
    if (lower == "resident")
    {
        output = domain::ClosePreference::Resident;
        return true;
    }
    return false;
}

[[nodiscard]] domain::SidebarForm ParseSidebarForm(const std::string_view value)
{
    return LowerAscii(TrimAscii(value)) == "compact" ? domain::SidebarForm::Compact
                                                     : domain::SidebarForm::Expanded;
}

[[nodiscard]] const char* ClosePreferenceValue(
    const domain::ClosePreference preference) noexcept
{
    switch (preference)
    {
    case domain::ClosePreference::Ask:
        return "ask";
    case domain::ClosePreference::Exit:
        return "exit";
    case domain::ClosePreference::Resident:
        return "resident";
    }
    return "ask";
}

[[nodiscard]] const char* SidebarFormValue(const domain::SidebarForm form) noexcept
{
    return form == domain::SidebarForm::Compact ? "compact" : "expanded";
}

[[nodiscard]] domain::SettingsError AtLine(const domain::SettingsErrorCode code,
                                           const std::size_t line) noexcept
{
    return domain::SettingsError{code, line};
}

} // namespace

std::expected<int, domain::SettingsError> SettingsFormatVersion(
    const std::string_view text)
{
    if (text.size() > kMaximumSettingsBytes)
    {
        return std::unexpected(
            domain::SettingsError{domain::SettingsErrorCode::DocumentTooLarge, 0});
    }

    std::string section;
    bool sawFormatVersion = false;
    int formatVersion = 0;
    std::size_t lineNumber = 0;
    std::size_t offset = 0;
    while (offset <= text.size())
    {
        ++lineNumber;
        const std::size_t end = text.find('\n', offset);
        const std::size_t count =
            end == std::string_view::npos ? text.size() - offset : end - offset;
        std::string_view line = text.substr(offset, count);
        if (!line.empty() && line.back() == '\r')
        {
            line.remove_suffix(1);
        }
        offset = end == std::string_view::npos ? text.size() + 1 : end + 1;

        const std::string_view trimmed = TrimAscii(line);
        if (trimmed.empty() || trimmed.front() == ';' || trimmed.front() == '#')
        {
            continue;
        }
        if (trimmed.front() == '[')
        {
            if (trimmed.size() < 3 || trimmed.back() != ']')
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::InvalidSection, lineNumber));
            }
            section = LowerAscii(TrimAscii(trimmed.substr(1, trimmed.size() - 2)));
            continue;
        }

        const std::size_t separator = line.find('=');
        if (separator == std::string_view::npos)
        {
            continue;
        }
        const std::string key = LowerAscii(TrimAscii(line.substr(0, separator)));
        if (section != "metadata" || key != "formatversion")
        {
            continue;
        }
        if (sawFormatVersion)
        {
            return std::unexpected(
                AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
        }
        sawFormatVersion = true;
        if (!ParseInt(line.substr(separator + 1), formatVersion) || formatVersion < 1)
        {
            return std::unexpected(
                AtLine(domain::SettingsErrorCode::InvalidValue, lineNumber));
        }
    }
    return formatVersion;
}

std::expected<domain::AppSettings, domain::SettingsError> ParseSettings(
    const std::string_view text)
{
    if (text.size() > kMaximumSettingsBytes)
    {
        return std::unexpected(
            domain::SettingsError{domain::SettingsErrorCode::DocumentTooLarge, 0});
    }

    const auto formatVersion = SettingsFormatVersion(text);
    if (!formatVersion)
    {
        return std::unexpected(formatVersion.error());
    }
    if (*formatVersion > kCurrentSettingsFormatVersion)
    {
        return std::unexpected(domain::SettingsError{
            domain::SettingsErrorCode::UnsupportedFormatVersion, 0});
    }

    domain::AppSettings settings;
    std::string section;
    std::set<std::string> seen;
    bool sawWindowX = false;
    bool sawWindowY = false;
    bool sawWindowWidth = false;
    bool sawWindowHeight = false;
    bool sawWindowDpi = false;

    std::size_t lineNumber = 0;
    std::size_t offset = 0;
    while (offset <= text.size())
    {
        ++lineNumber;
        const std::size_t end = text.find('\n', offset);
        const std::size_t count =
            end == std::string_view::npos ? text.size() - offset : end - offset;
        std::string_view line = text.substr(offset, count);
        if (!line.empty() && line.back() == '\r')
        {
            line.remove_suffix(1);
        }
        offset = end == std::string_view::npos ? text.size() + 1 : end + 1;

        const std::string_view trimmed = TrimAscii(line);
        if (trimmed.empty() || trimmed.front() == ';' || trimmed.front() == '#')
        {
            continue;
        }
        if (trimmed.front() == '[')
        {
            if (trimmed.size() < 3 || trimmed.back() != ']')
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::InvalidSection, lineNumber));
            }
            section = LowerAscii(TrimAscii(trimmed.substr(1, trimmed.size() - 2)));
            if (section.empty())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::InvalidSection, lineNumber));
            }
            continue;
        }

        const std::size_t separator = line.find('=');
        if (separator == std::string_view::npos)
        {
            return std::unexpected(
                AtLine(domain::SettingsErrorCode::MissingEquals, lineNumber));
        }
        const std::string key = LowerAscii(TrimAscii(line.substr(0, separator)));
        const std::string_view value = line.substr(separator + 1);
        if (key.empty() || section.empty())
        {
            return std::unexpected(
                AtLine(domain::SettingsErrorCode::MissingSectionOrKey, lineNumber));
        }

        const std::string fullKey = section + "." + key;
        const auto markSeen = [&]() { return seen.insert(fullKey).second; };
        const auto invalidValue = [&]() {
            return std::unexpected(
                AtLine(domain::SettingsErrorCode::InvalidValue, lineNumber));
        };

        if (fullKey == "credential.password")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            settings.password.assign(value);
            continue;
        }
        if (fullKey == "startup.loginunlock")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            if (!ParseBool(value, settings.loginUnlock))
            {
                return invalidValue();
            }
            continue;
        }
        if (fullKey == "startup.residentstartup")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            if (!ParseBool(value, settings.residentStartup))
            {
                return invalidValue();
            }
            continue;
        }
        if (fullKey == "startup.delayseconds")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            if (!ParseInt(value, settings.loginDelaySeconds))
            {
                return invalidValue();
            }
            continue;
        }
        if (fullKey == "startup.timeoutseconds")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            if (!ParseInt(value, settings.unlockTimeoutSeconds))
            {
                return invalidValue();
            }
            continue;
        }
        if (fullKey == "window.closepreference")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            if (!ParseClosePreference(value, settings.closePreference))
            {
                return invalidValue();
            }
            continue;
        }
        if (fullKey == "window.sidebarform")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            settings.sidebarPresentation.form = ParseSidebarForm(value);
            continue;
        }
        if (fullKey == "window.sidebarexpandedwidth")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            int width = 0;
            if (ParseInt(value, width) && domain::IsValidSidebarExpandedWidth(width))
            {
                settings.sidebarPresentation.expandedWidth = width;
            }
            else
            {
                settings.sidebarPresentation.expandedWidth.reset();
            }
            continue;
        }
        if (fullKey == "window.x")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            if (!ParseInt(value, settings.window.x))
            {
                return invalidValue();
            }
            sawWindowX = true;
            continue;
        }
        if (fullKey == "window.y")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            if (!ParseInt(value, settings.window.y))
            {
                return invalidValue();
            }
            sawWindowY = true;
            continue;
        }
        if (fullKey == "window.width")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            if (!ParseInt(value, settings.window.width))
            {
                return invalidValue();
            }
            sawWindowWidth = true;
            continue;
        }
        if (fullKey == "window.height")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            if (!ParseInt(value, settings.window.height))
            {
                return invalidValue();
            }
            sawWindowHeight = true;
            continue;
        }
        if (fullKey == "window.dpi")
        {
            if (!markSeen())
            {
                return std::unexpected(
                    AtLine(domain::SettingsErrorCode::DuplicateKey, lineNumber));
            }
            int dpi = 0;
            if (!ParseInt(value, dpi) || dpi < 0)
            {
                return invalidValue();
            }
            settings.window.dpi = static_cast<unsigned int>(dpi);
            sawWindowDpi = true;
        }
        // Unknown sections and keys are accepted for forward compatibility.
    }

    const int placementFields =
        static_cast<int>(sawWindowX) + static_cast<int>(sawWindowY) +
        static_cast<int>(sawWindowWidth) + static_cast<int>(sawWindowHeight);
    if ((placementFields != 0 && placementFields != 4) ||
        (sawWindowDpi && placementFields != 4))
    {
        return std::unexpected(domain::SettingsError{
            domain::SettingsErrorCode::IncompleteWindowPlacement, 0});
    }
    settings.window.valid = placementFields == 4;
    if (auto validation = domain::ValidateSettings(settings); !validation)
    {
        return std::unexpected(validation.error());
    }
    return settings;
}

std::expected<std::string, domain::SettingsError> SerializeSettings(
    const domain::AppSettings& settings)
{
    if (auto validation = domain::ValidateSettings(settings); !validation)
    {
        return std::unexpected(validation.error());
    }

    std::ostringstream output;
    output << "[Metadata]\r\n"
           << "FormatVersion=" << kCurrentSettingsFormatVersion << "\r\n\r\n"
           << "[Credential]\r\n"
           << "Password=" << settings.password << "\r\n\r\n"
           << "[Startup]\r\n"
           << "LoginUnlock=" << (settings.loginUnlock ? "true" : "false") << "\r\n"
           << "ResidentStartup=" << (settings.residentStartup ? "true" : "false")
           << "\r\n"
           << "DelaySeconds=" << settings.loginDelaySeconds << "\r\n"
           << "TimeoutSeconds=" << settings.unlockTimeoutSeconds << "\r\n\r\n"
           << "[Window]\r\n"
           << "ClosePreference=" << ClosePreferenceValue(settings.closePreference)
           << "\r\n"
           << "SidebarForm=" << SidebarFormValue(settings.sidebarPresentation.form)
           << "\r\n";
    if (settings.sidebarPresentation.expandedWidth)
    {
        output << "SidebarExpandedWidth=" << *settings.sidebarPresentation.expandedWidth
               << "\r\n";
    }
    if (settings.window.valid)
    {
        output << "X=" << settings.window.x << "\r\n"
               << "Y=" << settings.window.y << "\r\n"
               << "Width=" << settings.window.width << "\r\n"
               << "Height=" << settings.window.height << "\r\n";
        if (settings.window.dpi != 0)
        {
            output << "Dpi=" << settings.window.dpi << "\r\n";
        }
    }
    return output.str();
}

} // namespace opa::application
