#pragma once

#include "media/stream.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace videam::media {

    class Composition {
        public:
            std::vector<Track> tracks() const;

            inline std::vector<Track>& tracksFor(MediaType mediaType)
            {
                return tracks_.at(static_cast<std::size_t>(mediaType));
            }

            inline const std::vector<Track>& tracksFor(MediaType mediaType) const
            {
                return tracks_.at(static_cast<std::size_t>(mediaType));
            }

            std::size_t trackIndex(MediaType mediaType, std::size_t index) const;

            bool hasVideo() const;

            std::size_t getDefault(MediaType mediaType) const;

            bool setLanguage(MediaType mediaType, std::size_t index, std::string language);

            bool setTitle(MediaType mediaType, std::size_t index, std::string title);

            bool setDefault(MediaType mediaType, std::size_t index);

            void clear();

            bool addTrack(const MediaStream& stream, std::string& error);

            bool removeTrack(MediaType mediaType, std::size_t index);

            bool moveTrack(MediaType mediaType, std::size_t index, std::size_t newIndex);

            bool removeMediaFile(const std::string& path);

            bool compose(const std::string& outputPath, std::string& error, const std::function<void()>& onWritingStarted = {}) const;

        private:
            std::array<std::vector<Track>, 3> tracks_;
    };

}
