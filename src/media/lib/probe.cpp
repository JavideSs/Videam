#include "media/lib/ffmpeg.h"
#include "ui/customWx.h"

#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <wx/intl.h>

extern "C" {
    #include <libavcodec/avcodec.h>
    #include <libavformat/avformat.h>
    #include <libavutil/avutil.h>
    #include <libavutil/channel_layout.h>
    #include <libavutil/dict.h>
    #include <libavutil/error.h>
    #include <libavutil/pixdesc.h>
    #include <libavutil/rational.h>
    #include <libavutil/samplefmt.h>
}

namespace videam::media::lib {
    namespace {

        MediaType mediaTypeFor(AVMediaType type)
        {
            switch (type) {
                case AVMEDIA_TYPE_VIDEO: return MediaType::Video;
                case AVMEDIA_TYPE_AUDIO: return MediaType::Audio;
                case AVMEDIA_TYPE_SUBTITLE: return MediaType::Subtitle;
                default: return MediaType::Other;
            }
        }

        std::string details(const AVStream* stream, const AVCodecParameters* parameters, const AVCodecDescriptor* descriptor = nullptr)
        {
            std::ostringstream details;
            const auto appendSeparator = [&details]() {
                if (details.tellp() > 0)
                    details << " · ";
            };

            switch (parameters->codec_type) {
                case AVMEDIA_TYPE_VIDEO:
                {
                    // Resolution
                    if (parameters->width > 0 && parameters->height > 0)
                        details << parameters->width << 'x' << parameters->height;

                    // Frame rate
                    AVRational frameRate = stream->avg_frame_rate;
                    if (frameRate.num <= 0 || frameRate.den <= 0)
                        frameRate = stream->r_frame_rate;
                    if (frameRate.num > 0 && frameRate.den > 0) {
                        appendSeparator();
                        details << av_q2d(frameRate) << " FPS";
                    }

                    // Pixel format
                    if (parameters->format >= 0) {
                        const char* name = av_get_pix_fmt_name(static_cast<AVPixelFormat>(parameters->format));
                        if (name) {
                            appendSeparator();
                            details << name;
                        }
                    }
                    break;
                }

                case AVMEDIA_TYPE_AUDIO:
                {
                    // Channel
                    char channels[64]{};
                    if (av_channel_layout_describe(
                            &parameters->ch_layout, channels, sizeof(channels)) >= 0) {
                        appendSeparator();
                        details << channels;
                    }

                    // Sample rate
                    if (parameters->sample_rate > 0) {
                        appendSeparator();
                        details << parameters->sample_rate << " Hz";
                    }

                    // Sample format
                    if (parameters->format >= 0) {
                        const char* name = av_get_sample_fmt_name(static_cast<AVSampleFormat>(parameters->format));
                        if (name) {
                            appendSeparator();
                            details << name;
                        }
                    }
                    break;
                }

                case AVMEDIA_TYPE_SUBTITLE:
                {
                    // Subtitle type
                    if (descriptor && (descriptor->props & AV_CODEC_PROP_BITMAP_SUB)) {
                        details << videam::ui::toStdString(_("Bitmap"));
                    } else if (descriptor && (descriptor->props & AV_CODEC_PROP_TEXT_SUB)) {
                        details << videam::ui::toStdString(_("Text"));
                    }
                    break;
                }

                default:
                    break;
            }

            if (parameters->bit_rate > 0) {
                appendSeparator();
                details << parameters->bit_rate / 1000 << " kb/s";
            }

            return details.str();
        }

        std::string metadata(AVDictionary* dictionary, const char* key)
        {
            const AVDictionaryEntry* entry = av_dict_get(dictionary, key, nullptr, 0);
            return entry && entry->value ? entry->value : "";
        }

    }

    bool readStreams(const std::string& path, std::vector<MediaStream>& streams, std::string& error)
    {
        AVFormatContext* rawContext = nullptr;
        int ret = avformat_open_input(&rawContext, path.c_str(), nullptr, nullptr);
        if (ret < 0) {
            error = errorMessage(ret);
            return false;
        }
        std::unique_ptr<AVFormatContext, InputCloser> context(rawContext);

        ret = avformat_find_stream_info(context.get(), nullptr);
        if (ret < 0) {
            error = errorMessage(ret);
            return false;
        }

        for (unsigned int streamIndex = 0; streamIndex < context->nb_streams; ++streamIndex) {
            const AVStream* stream = context->streams[streamIndex];
            const AVCodecParameters* parameters = stream->codecpar;

            // Cover art is not a selectable video stream.
            if (parameters->codec_type == AVMEDIA_TYPE_VIDEO && (stream->disposition & AV_DISPOSITION_ATTACHED_PIC))
                continue;

            const AVCodecDescriptor* descriptor = avcodec_descriptor_get(parameters->codec_id);

            streams.push_back({
                static_cast<int>(stream->index),
                mediaTypeFor(parameters->codec_type),
                path,
                descriptor && descriptor->name ? descriptor->name : "",
                details(stream, parameters, descriptor),
                metadata(stream->metadata, "language"),
                metadata(stream->metadata, "title"),
                (stream->disposition & AV_DISPOSITION_DEFAULT) != 0
            });
        }

        return true;
    }

}
