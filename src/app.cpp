#include "app.h"

#include "ui/languages.h"
#include "ui/main.h"

#include <memory>
#include <utility>

#include <wx/config.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/translation.h>

namespace videam {

    bool VideamApp::OnInit()
    {
        wxTranslations::Set(new wxTranslations());
        auto* translations = wxTranslations::Get();
#ifdef __WXMSW__
        translations->SetLoader(new wxResourceTranslationsLoader());
#else
        const wxString executableDirectory = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
        wxFileTranslationsLoader::AddCatalogLookupPathPrefix(executableDirectory + wxFILE_SEP_PATH + "locale");
#endif
        auto config = std::make_unique<wxConfig>("Videam");
        wxString savedLanguage;
        auto language = wxLANGUAGE_DEFAULT;
        if (config->Read("Language", &savedLanguage)) {
            if (const auto languageIndex = ui::findLanguageOptionIndex(savedLanguage))
                language = ui::languageOptions[*languageIndex].language;
        }
        translations->SetLanguage(language);
        translations->AddCatalog("videam", wxLANGUAGE_ENGLISH_US);

        auto* frame = new ui::MainFrame(std::move(config));
        frame->Show(true);
        return true;
    }

}
