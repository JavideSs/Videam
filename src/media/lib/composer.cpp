#include "media/lib/ffmpeg.h"
#include "ui/customWx.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

#include <wx/intl.h>

extern "C" {
    #include <libavcodec/avcodec.h>
    #include <libavformat/avformat.h>
    #include <libavutil/avutil.h>
    #include <libavutil/dict.h>
    #include <libavutil/error.h>
    #include <libavutil/mathematics.h>
    #include <libavutil/rational.h>
}

namespace videam::media::lib {
    namespace {

        // Matroska is currently the only supported output container.
        constexpr const char* outputFormatName = "matroska";

        std::filesystem::path filesystemPath(const std::string& pathText)
        {
            return std::filesystem::path(std::u8string(pathText.begin(), pathText.end()));
        }

        bool validateOutputPath(const std::vector<Track>& tracks, const std::string& outputPath, std::string& error)
        {
            for (const auto& track : tracks) {
                std::error_code pathError;
                const auto mediaFile = filesystemPath(track.stream.file);
                if (std::filesystem::equivalent(mediaFile, filesystemPath(outputPath), pathError)) {
                    error = videam::ui::toStdString(_("The output file matches a source file."));
                    return false;
                }
                if (pathError && pathError != std::errc::no_such_file_or_directory) {
                    error = videam::ui::StdFormat(_("Could not check whether the output file matches a source file: %s"), pathError.message());
                    return false;
                }
            }
            return true;
        }

        std::string trackName(const Track& track)
        {
            return track.stream.file + ":" + std::to_string(track.stream.index);
        }

        AVMediaType avMediaType(MediaType mediaType)
        {
            switch (mediaType) {
                case MediaType::Video: return AVMEDIA_TYPE_VIDEO;
                case MediaType::Audio: return AVMEDIA_TYPE_AUDIO;
                case MediaType::Subtitle: return AVMEDIA_TYPE_SUBTITLE;
                default: return AVMEDIA_TYPE_UNKNOWN;
            }
        }

        class TrackProcessor {
            public:
                virtual ~TrackProcessor() = default;

                virtual bool process(AVPacket* packet, std::string& error) = 0;

                virtual bool flush(std::string& error) = 0;
        };

        class CopyProcessor final : public TrackProcessor {
            public:
                CopyProcessor(AVFormatContext* outputContext, const AVStream* inputStream, AVStream* outputStream) :
                    outputContext_(outputContext), inputStream_(inputStream), outputStream_(outputStream)
                {
                }

                bool configure(std::string& error)
                {
                    const int ret = avcodec_parameters_copy(outputStream_->codecpar, inputStream_->codecpar);
                    if (ret < 0) {
                        error = errorMessage(ret);
                        return false;
                    }

                    outputStream_->codecpar->codec_tag = 0;
                    outputStream_->sample_aspect_ratio = inputStream_->sample_aspect_ratio;
                    outputStream_->avg_frame_rate = inputStream_->avg_frame_rate;

                    return true;
                }

                bool process(AVPacket* packet, std::string& error) override
                {
                    av_packet_rescale_ts(packet, inputStream_->time_base, outputStream_->time_base);
                    // Time-base rounding can collapse DTS values; the muxer requires them to increase.
                    if (packet->dts != AV_NOPTS_VALUE) {
                        if (lastDts_ != AV_NOPTS_VALUE && packet->dts <= lastDts_) {
                            const std::int64_t step = outputStream_->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && packet->duration > 0 ? packet->duration : 1;
                            const std::int64_t shift = lastDts_ + step - packet->dts;
                            packet->dts += shift;
                            if (packet->pts != AV_NOPTS_VALUE)
                                packet->pts += shift;
                        }
                        lastDts_ = packet->dts;
                    }

                    packet->stream_index = outputStream_->index;
                    packet->pos = -1;
                    const int ret = av_interleaved_write_frame(outputContext_, packet);
                    if (ret < 0) {
                        error = errorMessage(ret);
                        return false;
                    }
                    return true;
                }

                bool flush(std::string&) override
                {
                    return true;
                }

            private:
                AVFormatContext* outputContext_;
                const AVStream* inputStream_;
                AVStream* outputStream_;
                std::int64_t lastDts_ = AV_NOPTS_VALUE;
        };

        std::unique_ptr<TrackProcessor> makeProcessor(AVFormatContext* outputContext, const AVStream* inputStream, AVStream* outputStream, std::string& error)
        {
            const AVCodecID codec = inputStream->codecpar->codec_id;

            if (avformat_query_codec(outputContext->oformat, codec, FF_COMPLIANCE_NORMAL) == 0) {
                error = videam::ui::StdFormat(_("The codec '%s' is not supported."), avcodec_get_name(codec));
                return nullptr;
            }

            auto copier = std::make_unique<CopyProcessor>(outputContext, inputStream, outputStream);
            if (!copier->configure(error))
                return nullptr;
            return copier;
        }

        class OutputMediaFile {
            public:
                ~OutputMediaFile()
                {
                    close();
                }

                AVFormatContext* context() const
                {
                    return context_;
                }

                bool init(const std::string& outputPath, std::string& error)
                {
                    outputPath_ = outputPath;

                    const int ret = avformat_alloc_output_context2(&context_, nullptr, outputFormatName, outputPath.c_str());
                    if (ret < 0) {
                        error = errorMessage(ret);
                        return false;
                    }
                    if (!context_) {
                        error = videam::ui::toStdString(_("Could not prepare the output format."));
                        return false;
                    }
                    return true;
                }

                bool writeHeader(std::string& error)
                {
                    // Some muxers write to memory and do not need a file AVIOContext.
                    if (!(context_->oformat->flags & AVFMT_NOFILE)) {
                        const int ret = avio_open(&context_->pb, outputPath_.c_str(), AVIO_FLAG_WRITE);
                        if (ret < 0) {
                            error = errorMessage(ret);
                            return false;
                        }
                        isFileCreated_ = true;
                    }

                    const int ret = avformat_write_header(context_, nullptr);
                    if (ret < 0) {
                        error = errorMessage(ret);
                        return false;
                    }
                    return true;
                }

                bool finish(std::string& error)
                {
                    int ret = av_write_trailer(context_);
                    if (context_->pb && !(context_->oformat->flags & AVFMT_NOFILE)) {
                        const int closeRet = avio_closep(&context_->pb);
                        if (ret >= 0)
                            ret = closeRet;
                    }
                    close();
                    if (ret < 0) {
                        error = errorMessage(ret);
                        return false;
                    }
                    isFinished_ = true;
                    return true;
                }

                void discard(std::string& error)
                {
                    close();

                    if (!isFileCreated_ || isFinished_)
                        return;

                    std::error_code removeError;
                    std::filesystem::remove(filesystemPath(outputPath_), removeError);
                    if (removeError) {
                        error += videam::ui::StdFormat(_(" Could not remove the incomplete file '%s': %s"), outputPath_, removeError.message());
                    }
                    isFileCreated_ = false;
                }

            private:
                AVFormatContext* context_ = nullptr;

                std::string outputPath_;
                bool isFileCreated_ = false;
                bool isFinished_ = false;

                void close()
                {
                    if (!context_)
                        return;

                    if (context_->pb && !(context_->oformat->flags & AVFMT_NOFILE))
                        avio_closep(&context_->pb);

                    avformat_free_context(context_);
                    context_ = nullptr;
                }

        };

        class InputMediaFile {
            public:

                const std::string& path() const
                {
                    return path_;
                }

                bool hasPacket() const
                {
                    return hasPacket_;
                }

                std::int64_t nextTimestamp() const
                {
                    return nextTimestamp_;
                }

                bool open(const std::string& path, std::string& error)
                {
                    AVFormatContext* raw = nullptr;
                    int ret = avformat_open_input(&raw, path.c_str(), nullptr, nullptr);
                    if (ret < 0) {
                        error = errorMessage(ret);
                        return false;
                    }
                    context_.reset(raw);

                    ret = avformat_find_stream_info(raw, nullptr);
                    if (ret < 0) {
                        error = errorMessage(ret);
                        return false;
                    }

                    packet_.reset(av_packet_alloc());
                    if (!packet_) {
                        error = videam::ui::toStdString(_("Out of memory while allocating a media packet."));
                        return false;
                    }

                    path_ = path;
                    processors_.resize(raw->nb_streams);
                    streamTimings_.resize(raw->nb_streams);
                    return true;
                }

                bool addTrack(AVFormatContext* outputContext, const Track& track, std::string& error)
                {
                    const long streamIndex = track.stream.index;

                    if (streamIndex < 0 || static_cast<unsigned long>(streamIndex) >= context_->nb_streams) {
                        error = videam::ui::toStdString(_("The stream does not exist in the file."));
                        return false;
                    }

                    const AVStream* stream = context_->streams[streamIndex];

                    if (stream->codecpar->codec_type != avMediaType(track.stream.type)) {
                        error = videam::ui::toStdString(_("The stream type does not match the saved type."));
                        return false;
                    }
                    if (processors_[streamIndex]) {
                        error = videam::ui::toStdString(_("The stream is already in the composition."));
                        return false;
                    }

                    AVStream* outputStream = avformat_new_stream(outputContext, nullptr);
                    if (!outputStream) {
                        error = videam::ui::toStdString(_("Out of memory while creating the output stream."));
                        return false;
                    }

                    if (!track.language.empty())
                        av_dict_set(&outputStream->metadata, "language", track.language.c_str(), 0);
                    if (!track.title.empty())
                        av_dict_set(&outputStream->metadata, "title", track.title.c_str(), 0);
                    outputStream->disposition = (stream->disposition & ~AV_DISPOSITION_DEFAULT) | (track.isDefault ? AV_DISPOSITION_DEFAULT : 0);

                    auto processor = makeProcessor(outputContext, stream, outputStream, error);
                    if (!processor)
                        return false;
                    processors_[streamIndex] = std::move(processor);

                    return true;
                }

                bool start(std::string& error)
                {
                    return readNext(error);
                }

                bool writeNextPacket(std::string& error)
                {
                    const auto streamIndex = static_cast<std::size_t>(packet_->stream_index);
                    if (!processors_[streamIndex]->process(packet_.get(), error))
                        return false;
                    return readNext(error);
                }

                bool flush(std::string& error)
                {
                    for (auto& processor : processors_)
                        if (processor && !processor->flush(error))
                            return false;
                    return true;
                }

            private:
                std::unique_ptr<AVFormatContext, InputCloser> context_;

                struct PacketDeleter {
                    void operator()(AVPacket* packet) const {
                        av_packet_free(&packet);
                    }
                };
                std::unique_ptr<AVPacket, PacketDeleter> packet_;

                std::string path_;
                std::vector<std::unique_ptr<TrackProcessor>> processors_;
                struct StreamTiming {
                    std::int64_t nextDts = AV_NOPTS_VALUE;
                    std::int64_t lastDts = AV_NOPTS_VALUE;
                    std::int64_t ptsDtsOffset = AV_NOPTS_VALUE;
                };
                std::vector<StreamTiming> streamTimings_;

                bool hasPacket_ = false;
                std::int64_t nextTimestamp_ = 0;

                // Normalize packet timestamps and keep DTS increasing per stream.
                bool normalizeTimestamps(std::size_t streamIndex, std::string& error)
                {
                    const AVStream* stream = context_->streams[streamIndex];
                    auto& streamTiming = streamTimings_[streamIndex];

                    // Subtract the common file start in this stream's time base, preserving track offsets.
                    if (context_->start_time != AV_NOPTS_VALUE) {
                        const auto offset = av_rescale_q(context_->start_time, AV_TIME_BASE_Q, stream->time_base);
                        if (packet_->pts != AV_NOPTS_VALUE)
                            packet_->pts -= offset;
                        if (packet_->dts != AV_NOPTS_VALUE)
                            packet_->dts -= offset;
                    }

                    // PTS is presentation time and DTS is decode time; save their offset to rebuild a missing timestamp.
                    if (packet_->pts != AV_NOPTS_VALUE && packet_->dts != AV_NOPTS_VALUE)
                        streamTiming.ptsDtsOffset = packet_->pts - packet_->dts;

                    // Use the packet duration or estimate it from the video frame rate.
                    std::int64_t duration = packet_->duration;
                    if (duration <= 0 && stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
                        AVRational frameRate = stream->avg_frame_rate;
                        if (frameRate.num <= 0 || frameRate.den <= 0)
                            frameRate = stream->r_frame_rate;
                        if (frameRate.num > 0 && frameRate.den > 0 && stream->time_base.num > 0 && stream->time_base.den > 0) {
                            duration = std::max<std::int64_t>(1, av_rescale_q(1, av_inv_q(frameRate), stream->time_base));
                        }
                    }

                    // Fail if video timestamps are missing and no duration is available to reconstruct them.
                    if (stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && duration <= 0 && (packet_->pts == AV_NOPTS_VALUE || packet_->dts == AV_NOPTS_VALUE)) {
                        error = videam::ui::StdFormat(_("Could not reconstruct timestamps for video stream '%s:%zu'."), path_, streamIndex);
                        return false;
                    }
                    if (packet_->duration <= 0)
                        packet_->duration = duration;

                    // Rebuild missing DTS from the next expected time, saved offset, or PTS.
                    if (packet_->dts == AV_NOPTS_VALUE) {
                        if (streamTiming.nextDts != AV_NOPTS_VALUE)
                            packet_->dts = streamTiming.nextDts;
                        else if (packet_->pts != AV_NOPTS_VALUE && streamTiming.ptsDtsOffset != AV_NOPTS_VALUE)
                            packet_->dts = packet_->pts - streamTiming.ptsDtsOffset;
                        else
                            packet_->dts = packet_->pts != AV_NOPTS_VALUE ? packet_->pts : 0;
                    }

                    // Rebuild missing PTS from DTS and the saved offset, or use DTS if the offset is unknown.
                    if (packet_->pts == AV_NOPTS_VALUE) {
                        packet_->pts = packet_->dts;
                        if (streamTiming.ptsDtsOffset != AV_NOPTS_VALUE)
                            packet_->pts = packet_->dts + streamTiming.ptsDtsOffset;
                        else
                            packet_->pts = packet_->dts;
                    }

                    // Shift repeated or decreasing DTS forward, shifting PTS equally to preserve their offset.
                    if (streamTiming.lastDts != AV_NOPTS_VALUE && packet_->dts <= streamTiming.lastDts) {
                        const auto step = stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && duration > 0 ? duration : 1;
                        const auto shift = streamTiming.lastDts + step - packet_->dts;
                        packet_->dts += shift;
                        packet_->pts += shift;
                    }

                    streamTiming.lastDts = packet_->dts;
                    streamTiming.nextDts = packet_->dts + (duration > 0 ? duration : 1);
                    nextTimestamp_ = av_rescale_q(packet_->dts, stream->time_base, AV_TIME_BASE_Q);

                    return true;
                }

                bool readNext(std::string& error)
                {
                    std::size_t streamIndex;
                    do {
                        av_packet_unref(packet_.get());

                        const int ret = av_read_frame(context_.get(), packet_.get());
                        if (ret == AVERROR_EOF) {
                            hasPacket_ = false;
                            return true;
                        }
                        if (ret < 0) {
                            error = errorMessage(ret);
                            return false;
                        }

                        streamIndex = static_cast<std::size_t>(packet_->stream_index);
                        if (streamIndex >= processors_.size()) {
                            error = videam::ui::toStdString(_("The file contains a packet with an invalid stream index."));
                            return false;
                        }
                    } while (!processors_[streamIndex]);

                    if (!normalizeTimestamps(streamIndex, error))
                        return false;

                    hasPacket_ = true;
                    return true;
                }

        };

    }

    bool compose(const std::vector<Track>& tracks, const std::string& outputPath, std::string& error, const std::function<void()>& onWritingStarted)
    {
        error.clear();

        if (tracks.empty()) {
            error = videam::ui::toStdString(_("The composition contains no streams."));
            return false;
        }

        if (!validateOutputPath(tracks, outputPath, error))
            return false;

        OutputMediaFile output;
        if (!output.init(outputPath, error)) {
            error = videam::ui::StdFormat(_("Could not prepare the output file: %s"), error);
            return false;
        }

        std::vector<std::unique_ptr<InputMediaFile>> inputs;
        std::unordered_map<std::string, InputMediaFile*> inputsByPath;
        for (const auto& track : tracks) {
            auto [inputEntry, isNewInput] = inputsByPath.try_emplace(track.stream.file, nullptr);
            if (isNewInput) {
                auto newInput = std::make_unique<InputMediaFile>();
                if (!newInput->open(track.stream.file, error)) {
                    error = videam::ui::StdFormat(_("Could not open source file '%s': %s"), track.stream.file, error);
                    output.discard(error);
                    return false;
                }
                inputEntry->second = newInput.get();
                inputs.push_back(std::move(newInput));
            }

            if (!inputEntry->second->addTrack(output.context(), track, error)) {
                error = videam::ui::StdFormat(_("Could not prepare stream '%s': %s"), trackName(track), error);
                output.discard(error);
                return false;
            }
        }

        if (!output.writeHeader(error)) {
            error = videam::ui::StdFormat(_("Could not write the output file header: %s"), error);
            output.discard(error);
            return false;
        }

        if (onWritingStarted) {
            onWritingStarted();
        }

        for (auto& input : inputs) {
            if (!input->start(error)) {
                error = videam::ui::StdFormat(_("Could not read source file '%s': %s"), input->path(), error);
                output.discard(error);
                return false;
            }
        }

        InputMediaFile* nextInput;
        do {
            nextInput = nullptr;
            for (auto& input : inputs) {
                if (input->hasPacket() && (!nextInput || input->nextTimestamp() < nextInput->nextTimestamp()))
                    nextInput = input.get();
            }

            if (nextInput && !nextInput->writeNextPacket(error)) {
                error = videam::ui::StdFormat(_("Could not write the output file: %s"), error);
                output.discard(error);
                return false;
            }
        } while (nextInput != nullptr);

        for (auto& input : inputs) {
            if (!input->flush(error)) {
                error = videam::ui::StdFormat(_("Could not write the output file: %s"), error);
                output.discard(error);
                return false;
            }
        }

        if (!output.finish(error)) {
            error = videam::ui::StdFormat(_("Could not write the output file: %s"), error);
            output.discard(error);
            return false;
        }
        return true;
    }

}
