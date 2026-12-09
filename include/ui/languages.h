#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include <wx/translation.h>

namespace videam::ui {

    struct LanguageOption {
        const char* code;
        wxLanguage language;
        const char* label;
    };

    inline constexpr std::array languageOptions{
        LanguageOption{"en", wxLANGUAGE_ENGLISH_US, "English"},
        LanguageOption{"es", wxLANGUAGE_SPANISH, "Español"},
    };

    inline std::optional<std::size_t> findLanguageOptionIndex(const wxString& code)
    {
        for (std::size_t i = 0; i < languageOptions.size(); ++i) {
            if (code == languageOptions[i].code)
                return i;
        }
        return std::nullopt;
    }

}
