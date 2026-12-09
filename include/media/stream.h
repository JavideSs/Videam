#pragma once

#include <cstddef>
#include <string>

namespace videam::media {

    enum class MediaType
    {
        Video,
        Audio,
        Subtitle,
        Other
    };

    inline MediaType mediaTypeFor(std::size_t index)
    {
        switch (index) {
            case 0: return MediaType::Video;
            case 1: return MediaType::Audio;
            case 2: return MediaType::Subtitle;
            default: return MediaType::Other;
        }
    }

    struct MediaStream
    {
        long index = -1;
        MediaType type = MediaType::Other;
        std::string file;
        std::string codec;
        std::string details;
        std::string language;
        std::string title;
        bool isDefault;

        bool operator==(const MediaStream& other) const
        {
            return file == other.file && index == other.index;
        }
    };

    struct Track {
        MediaStream stream;
        std::string language;
        std::string title;
        bool isDefault;
    };

}
