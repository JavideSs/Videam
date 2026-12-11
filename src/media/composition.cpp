#include "media/composition.h"

#include "media/lib/ffmpeg.h"
#include "ui/customWx.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include <wx/intl.h>

namespace videam::media {

    std::vector<Track> Composition::tracks() const
    {
        std::vector<Track> result;
        for (const auto& tracks : tracks_)
            result.insert(result.end(), tracks.begin(), tracks.end());
        return result;
    }

    std::size_t Composition::trackIndex(MediaType mediaType, std::size_t index) const
    {
        for (std::size_t i = 0; i < static_cast<std::size_t>(mediaType); ++i)
            index += tracks_.at(i).size();
        return index;
    }

    bool Composition::hasVideo() const
    {
        return !tracksFor(MediaType::Video).empty();
    }

    std::size_t Composition::getDefault(MediaType mediaType) const
    {
        const auto& tracks = tracksFor(mediaType);
        for (std::size_t index = 0; index < tracks.size(); ++index)
            if (tracks[index].isDefault)
                return index;
        return std::size_t(-1);
    }

    bool Composition::setLanguage(MediaType mediaType, std::size_t index, std::string language)
    {
        auto& tracks = tracksFor(mediaType);
        if (index >= tracks.size() || tracks[index].language == language)
            return false;
        tracks[index].language = std::move(language);
        return true;
    }

    bool Composition::setTitle(MediaType mediaType, std::size_t index, std::string title)
    {
        auto& tracks = tracksFor(mediaType);
        if (index >= tracks.size() || tracks[index].title == title)
            return false;
        tracks[index].title = std::move(title);
        return true;
    }

    bool Composition::setDefault(MediaType mediaType, std::size_t index)
    {
        auto& tracks = tracksFor(mediaType);
        if (index >= tracks.size() || tracks[index].isDefault)
            return false;
        for (std::size_t currentIndex = 0; currentIndex < tracks.size(); ++currentIndex)
            tracks[currentIndex].isDefault = currentIndex == index;
        return true;
    }

    void Composition::clear()
    {
        for (auto& tracks : tracks_)
            tracks.clear();
    }


    bool Composition::addTrack(const MediaStream& stream, std::string& error)
    {
        auto& tracks = tracksFor(stream.type);

        if (std::find_if(tracks.begin(), tracks.end(),
            [&stream](const Track& track) {
                return track.stream == stream;
            }) != tracks.end()) {
            error = videam::ui::StdFormat(_("Track \"%s:%ld\" is already in the composition."), stream.file, stream.index);
            return false;
        }

        tracks.push_back({stream, stream.language, stream.title, tracks.empty()});

        return true;
    }

    bool Composition::removeTrack(MediaType mediaType, std::size_t index)
    {
        auto& tracks = tracksFor(mediaType);

        if (index >= tracks.size())
            return false;

        const bool removedDefault = tracks[index].isDefault;
        tracks.erase(tracks.begin() + index);
        if (removedDefault && !tracks.empty())
            tracks.front().isDefault = true;
        return true;
    }

    bool Composition::moveTrack(MediaType mediaType, std::size_t index, std::size_t newIndex)
    {
        auto& tracks = tracksFor(mediaType);

        if (index >= tracks.size() || newIndex >= tracks.size() || index == newIndex)
            return false;

        auto track = std::move(tracks[index]);
        tracks.erase(tracks.begin() + index);
        tracks.insert(tracks.begin() + newIndex, std::move(track));
        return true;
    }

    bool Composition::removeMediaFile(const std::string& path)
    {
        bool changed = false;
        for (auto& tracks : tracks_) {
            bool removedDefault = false;
            const auto removedCount = std::erase_if(tracks,
                [&path, &removedDefault](const Track& track) {
                    if (track.stream.file == path)
                        removedDefault |= track.isDefault;
                    return track.stream.file == path;
                }
            );
            changed |= removedCount > 0;
            if (removedDefault && !tracks.empty())
                tracks.front().isDefault = true;
        }
        return changed;
    }

    bool Composition::compose(const std::string& outputPath, std::string& error, const std::function<void()>& onWritingStarted) const
    {
        return lib::compose(tracks(), outputPath, error, onWritingStarted);
    }

}
