#pragma once

#include "media/stream.h"

#include <string>
#include <vector>

namespace videam::media {

    class MediaLibrary {
        public:
            inline const std::vector<MediaStream>& streams() const
            {
                return streams_;
            }

            std::vector<const MediaStream*> streamsFor(const std::string& path) const;

            std::vector<std::string> files() const;

            bool addFile(const std::string& path, std::string& error);

            bool removeFile(const std::string& path);

            bool moveFile(const std::string& path, std::size_t newIndex);

            void clear();

        private:
            std::vector<MediaStream> streams_;
    };

}
