#pragma once

#include "media/composition.h"
#include "media/library.h"

#include <string>

#include <wx/string.h>

namespace videam {

    struct ProjectDocument
    {
        static constexpr long formatVersion = 1;

        bool isDirty = false;
        std::string path;

        bool load(const std::string& path, media::MediaLibrary& mediaLibrary, media::Composition& composition, wxString& error);

        bool save(const media::MediaLibrary& mediaLibrary, const media::Composition& composition, wxString& error);

        void clear();
    };

}
