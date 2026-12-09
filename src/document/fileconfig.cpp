#include "document/fileconfig.h"

#include "ui/customWx.h"

#include <algorithm>
#include <cstddef>
#include <utility>

#include <wx/fileconf.h>
#include <wx/intl.h>

namespace videam {

    namespace {
        constexpr long maximumEntries = 1000;
        constexpr long oldestSupportedFormatVersion = 1;
    }

    bool ProjectDocument::save(const media::MediaLibrary& mediaLibrary, const media::Composition& composition, wxString& error)
    {
        if (path.empty()) {
            error = _("No output path was specified for the project.");
            return false;
        }

        wxFileConfig config("Videam", wxEmptyString, ui::toWxString(path), wxEmptyString, wxCONFIG_USE_LOCAL_FILE);
        bool writesSucceeded = config.DeleteAll();
        config.SetPath("/project");
        writesSucceeded &= config.Write("formatVersion", ProjectDocument::formatVersion);

        config.SetPath("/sources");
        const auto mediaFiles = mediaLibrary.files();
        writesSucceeded &= config.Write("count", static_cast<long>(mediaFiles.size()));
        for (std::size_t i = 0; i < mediaFiles.size(); ++i) {
            config.SetPath(wxString::Format("/sources/%lu", static_cast<unsigned long>(i)));
            writesSucceeded &= config.Write("path", ui::toWxString(mediaFiles[i]));
        }

        config.SetPath("/composition");
        const auto tracks = composition.tracks();
        writesSucceeded &= config.Write("count", static_cast<long>(tracks.size()));
        for (std::size_t i = 0; i < tracks.size(); ++i) {
            const auto& track = tracks[i];
            config.SetPath(wxString::Format("/composition/%lu", static_cast<unsigned long>(i)));
            writesSucceeded &= config.Write("file", ui::toWxString(track.stream.file));
            writesSucceeded &= config.Write("index", static_cast<long>(track.stream.index));
            writesSucceeded &= config.Write("language", ui::toWxString(track.language));
            writesSucceeded &= config.Write("title", ui::toWxString(track.title));
            writesSucceeded &= config.Write("isDefault", track.isDefault);
        }

        if (!writesSucceeded || !config.Flush()) {
            error = _("Could not write the project file.");
            return false;
        }

        isDirty = false;
        return true;
    }

    bool ProjectDocument::load(const std::string& path, media::MediaLibrary& mediaLibrary, media::Composition& composition, wxString& error)
    {
        media::MediaLibrary loadedLibrary;
        media::Composition loadedComposition;
        wxFileConfig config("Videam", wxEmptyString, ui::toWxString(path), wxEmptyString, wxCONFIG_USE_LOCAL_FILE);
        config.SetPath("/project");

        long version = 0;
        if (!config.Read("formatVersion", &version)
            || version < oldestSupportedFormatVersion || version > ProjectDocument::formatVersion
        ) {
            error = _("This is not a compatible Videam project file.");
            return false;
        }

        long sourceCount = 0;
        config.SetPath("/sources");
        if (!config.Read("count", &sourceCount) || sourceCount < 0 || sourceCount > maximumEntries) {
            error = _("The project does not contain a valid media file list.");
            return false;
        }
        for (long i = 0; i < sourceCount; ++i) {
            config.SetPath(wxString::Format("/sources/%ld", i));
            wxString mediaFile;
            if (!config.Read("path", &mediaFile) || mediaFile.empty()) {
                error = _("The project contains an invalid media file path.");
                return false;
            }
            std::string mediaError;
            if (!loadedLibrary.addFile(ui::toStdString(mediaFile), mediaError)) {
                error = ui::toWxString(mediaError);
                return false;
            }
        }

        long trackCount = 0;
        config.SetPath("/composition");
        if (!config.Read("count", &trackCount) || trackCount < 0 || trackCount > maximumEntries) {
            error = _("The project does not have a valid track composition.");
            return false;
        }
        const auto& availableStreams = loadedLibrary.streams();
        for (long i = 0; i < trackCount; ++i) {
            config.SetPath(wxString::Format("/composition/%ld", i));

            wxString mediaFile;
            long streamIndex = -1;
            wxString language;
            wxString title;
            bool isDefault = false;
            if (!config.Read("file", &mediaFile) || mediaFile.empty()
                || !config.Read("index", &streamIndex) || streamIndex < 0 || streamIndex > trackCount
                || !config.Read("language", &language)
                || !config.Read("title", &title)
                || !config.Read("isDefault", &isDefault)
            ) {
                error = _("The project contains a track with invalid metadata.");
                return false;
            }

            const auto stream = std::find_if(availableStreams.begin(), availableStreams.end(),
                [mediaFile = ui::toStdString(mediaFile), streamIndex](const media::MediaStream& item) {
                    return item.file == mediaFile && item.index == streamIndex;
                }
            );
            if (stream == availableStreams.end()) {
                error = _("The project contains a track that does not match its media files.");
                return false;
            }
            std::string compositionError;
            if (!loadedComposition.addTrack(*stream, compositionError)) {
                error = ui::toWxString(compositionError);
                return false;
            }

            const std::size_t index = loadedComposition.tracksFor(stream->type).size() - 1;
            loadedComposition.setLanguage(stream->type, index, ui::toStdString(language));
            loadedComposition.setTitle(stream->type, index, ui::toStdString(title));
            if (isDefault)
                loadedComposition.setDefault(stream->type, index);
        }

        mediaLibrary = std::move(loadedLibrary);
        composition = std::move(loadedComposition);
        this->path = path;
        isDirty = false;
        return true;
    }

    void ProjectDocument::clear()
    {
        isDirty = false;
        path.clear();
    }

}
