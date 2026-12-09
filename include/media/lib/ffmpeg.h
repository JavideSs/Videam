#pragma once

#include "media/composition.h"

#include <functional>
#include <string>
#include <vector>

extern "C" {
    #include <libavcodec/avcodec.h>
    #include <libavformat/avformat.h>
    #include <libavutil/avutil.h>
    #include <libavutil/error.h>
}

namespace videam::media::lib {

    inline std::string ffmpegVersion()
    {
        return av_version_info();
    }

    struct InputCloser {
        void operator()(AVFormatContext* context) const
        {
            avformat_close_input(&context);
        }
    };

    inline std::string errorMessage(int code)
    {
        char buffer[AV_ERROR_MAX_STRING_SIZE]{};
        av_strerror(code, buffer, sizeof(buffer));
        return buffer;
    }

    bool readStreams(const std::string& path, std::vector<MediaStream>& streams, std::string& error);

    bool compose(const std::vector<Track>& tracks, const std::string& outputPath, std::string& error, const std::function<void()>& onWritingStarted);

}
