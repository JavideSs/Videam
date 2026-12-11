#include "media/library.h"

#include "media/lib/ffmpeg.h"
#include "ui/customWx.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

#include <wx/intl.h>

namespace videam::media {

    std::vector<const MediaStream*> MediaLibrary::streamsFor(const std::string& path) const
    {
        std::vector<const MediaStream*> result;
        for (const auto& stream : streams_)
            if (stream.file == path && stream.type != MediaType::Other)
                result.push_back(&stream);
        return result;
    }

    std::vector<std::string> MediaLibrary::files() const
    {
        std::vector<std::string> result;
        for (const auto& stream : streams_)
            if (std::find(result.begin(), result.end(), stream.file) == result.end())
                result.push_back(stream.file);
        return result;
    }

    bool MediaLibrary::addFile(const std::string& path, std::string& error)
    {
        if (std::find_if(streams_.begin(), streams_.end(),
            [&path](const MediaStream& stream) {
                return stream.file == path;
            }) != streams_.end()
        ) {
            error = videam::ui::StdFormat(_("The file \"%s\" is already in the library."), path);
            return false;
        }

        std::vector<MediaStream> streams;
        if (!lib::readStreams(path, streams, error))
            return false;
        if (streams.empty()) {
            error = videam::ui::StdFormat(_("The file \"%s\" contains no media streams."), path);
            return false;
        }

        streams_.insert(streams_.end(), std::make_move_iterator(streams.begin()), std::make_move_iterator(streams.end()));
        return true;
    }

    bool MediaLibrary::removeFile(const std::string& path)
    {
        return std::erase_if(streams_,
            [&path](const MediaStream& stream) {
                return stream.file == path;
            }
        ) > 0;
    }

    bool MediaLibrary::moveFile(const std::string& path, std::size_t newIndex)
    {
        const auto filePaths = files();

        const auto file = std::find(filePaths.begin(), filePaths.end(), path);
        const std::size_t currentIndex = static_cast<std::size_t>(file - filePaths.begin());

        if (file == filePaths.end() || newIndex >= filePaths.size() || currentIndex == newIndex)
            return false;

        const auto fileBegin = std::find_if(streams_.begin(), streams_.end(),
            [&path](const MediaStream& stream) {
                return stream.file == path;
            }
        );
        const auto fileEnd = std::find_if(fileBegin, streams_.end(),
            [&path](const MediaStream& stream) {
                return stream.file != path;
            }
        );

        const auto& targetFile = filePaths[newIndex];
        const auto targetBegin = std::find_if(streams_.begin(), streams_.end(),
            [&targetFile](const MediaStream& stream) {
                return stream.file == targetFile;
            }
        );
        const auto targetEnd = std::find_if(targetBegin, streams_.end(),
            [&targetFile](const MediaStream& stream) {
                return stream.file != targetFile;
            }
        );

        if (currentIndex < newIndex)
            std::rotate(fileBegin, fileEnd, targetEnd);
        else
            std::rotate(targetBegin, fileBegin, fileEnd);

        return true;
    }

    void MediaLibrary::clear()
    {
        streams_.clear();
    }

}
