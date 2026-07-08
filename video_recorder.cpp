#include "video_recorder.hpp"

#include <iostream>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/opt.h>
#include <libavutil/imgutils.h>
#include <libavutil/channel_layout.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}

VideoRecorder::VideoRecorder() {}

VideoRecorder::~VideoRecorder()
{
    Cleanup();
}

bool VideoRecorder::Start(const std::string& filename, int width, int height, int fps)
{
    if (recording_) return false;

    filename_ = filename;
    width_ = width;
    height_ = height;
    fps_ = fps;
    frameCount_ = 0;
    paused_ = false;

    // Allocate format context
    if (avformat_alloc_output_context2(&fmtCtx_, nullptr, nullptr, filename.c_str()) < 0)
    {
        return false;
    }

    // Find H.264 encoder
    const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_H264);
    if (!codec)
    {
        Cleanup();
        return false;
    }

    // Allocate stream
    stream_ = avformat_new_stream(fmtCtx_, nullptr);
    if (!stream_)
    {
        Cleanup();
        return false;
    }

    // Allocate codec context
    codecCtx_ = avcodec_alloc_context3(codec);
    if (!codecCtx_)
    {
        Cleanup();
        return false;
    }

    codecCtx_->width = width;
    codecCtx_->height = height;
    codecCtx_->time_base = AVRational{1, fps};
    codecCtx_->framerate = AVRational{fps, 1};
    codecCtx_->pix_fmt = AV_PIX_FMT_YUV420P;
    codecCtx_->gop_size = 12;

    if (fmtCtx_->oformat->flags & AVFMT_GLOBALHEADER)
    {
        codecCtx_->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    // Set ultrafast preset for real-time capture
    av_opt_set(codecCtx_->priv_data, "preset", "ultrafast", 0);
    av_opt_set(codecCtx_->priv_data, "tune", "zerolatency", 0);

    if (avcodec_open2(codecCtx_, codec, nullptr) < 0)
    {
        Cleanup();
        return false;
    }

    if (avcodec_parameters_from_context(stream_->codecpar, codecCtx_) < 0)
    {
        Cleanup();
        return false;
    }

    // ----------------------------------------------------
    // SETUP AUDIO STREAM
    // ----------------------------------------------------
    const AVCodec* audioCodec = avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (audioCodec)
    {
        audioStream_ = avformat_new_stream(fmtCtx_, nullptr);
        if (audioStream_)
        {
            audioCodecCtx_ = avcodec_alloc_context3(audioCodec);
            if (audioCodecCtx_)
            {
                audioCodecCtx_->sample_fmt = AV_SAMPLE_FMT_FLTP;
                audioCodecCtx_->bit_rate = 128000;
                audioCodecCtx_->sample_rate = 44100;
                audioCodecCtx_->ch_layout = AV_CHANNEL_LAYOUT_STEREO;
                audioCodecCtx_->time_base = AVRational{1, 44100};

                if (fmtCtx_->oformat->flags & AVFMT_GLOBALHEADER)
                {
                    audioCodecCtx_->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
                }

                if (avcodec_open2(audioCodecCtx_, audioCodec, nullptr) >= 0)
                {
                    avcodec_parameters_from_context(audioStream_->codecpar, audioCodecCtx_);
                }
                else
                {
                    avcodec_free_context(&audioCodecCtx_);
                    audioCodecCtx_ = nullptr;
                }
            }
        }
    }

    // Setup Resampler
    if (audioCodecCtx_)
    {
        AVChannelLayout inLayout = AV_CHANNEL_LAYOUT_STEREO;
        AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_STEREO;

        int swrRet = swr_alloc_set_opts2(&swrCtx_,
                                         &outLayout,
                                         audioCodecCtx_->sample_fmt,
                                         audioCodecCtx_->sample_rate,
                                         &inLayout,
                                         AV_SAMPLE_FMT_FLT, // Raylib mixed float format
                                         44100, // Raylib mixed sample rate
                                         0, nullptr);

        if (swrRet < 0 || !swrCtx_ || swr_init(swrCtx_) < 0)
        {
            if (swrCtx_)
            {
                swr_free(&swrCtx_);
                swrCtx_ = nullptr;
            }
        }
    }

    // Allocate audio frame
    if (audioCodecCtx_ && swrCtx_)
    {
        audioFrame_ = av_frame_alloc();
        if (audioFrame_)
        {
            int frameSize = audioCodecCtx_->frame_size > 0 ? audioCodecCtx_->frame_size : 1024;
            audioFrame_->nb_samples = frameSize;
            audioFrame_->format = audioCodecCtx_->sample_fmt;
            audioFrame_->sample_rate = audioCodecCtx_->sample_rate;
            audioFrame_->ch_layout = audioCodecCtx_->ch_layout;

            if (av_frame_get_buffer(audioFrame_, 0) < 0)
            {
                av_frame_free(&audioFrame_);
                audioFrame_ = nullptr;
            }
        }
    }

    audioSampleCount_ = 0;
    {
        std::lock_guard<std::mutex> lock(audioMutex_);
        audioQueue_.clear();
    }

    // Open file
    if (!(fmtCtx_->oformat->flags & AVFMT_NOFILE))
    {
        if (avio_open(&fmtCtx_->pb, filename.c_str(), AVIO_FLAG_WRITE) < 0)
        {
            Cleanup();
            return false;
        }
    }

    // Write header
    if (avformat_write_header(fmtCtx_, nullptr) < 0)
    {
        Cleanup();
        return false;
    }

    // Allocate input frame (RGBA)
    inFrame_ = av_frame_alloc();
    if (!inFrame_)
    {
        Cleanup();
        return false;
    }
    inFrame_->format = AV_PIX_FMT_RGBA;
    inFrame_->width = width;
    inFrame_->height = height;
    if (av_frame_get_buffer(inFrame_, 0) < 0)
    {
        Cleanup();
        return false;
    }

    // Allocate output frame (YUV420P)
    outFrame_ = av_frame_alloc();
    if (!outFrame_)
    {
        Cleanup();
        return false;
    }
    outFrame_->format = AV_PIX_FMT_YUV420P;
    outFrame_->width = width;
    outFrame_->height = height;
    if (av_frame_get_buffer(outFrame_, 0) < 0)
    {
        Cleanup();
        return false;
    }

    // Create SwsContext
    swsCtx_ = sws_getContext(width, height, AV_PIX_FMT_RGBA,
                             width, height, AV_PIX_FMT_YUV420P,
                             SWS_BICUBIC, nullptr, nullptr, nullptr);
    if (!swsCtx_)
    {
        Cleanup();
        return false;
    }

    recording_ = true;
    return true;
}

void VideoRecorder::RecordFrame(const unsigned char* rgbaPixels)
{
    if (!recording_ || paused_ || !fmtCtx_ || !codecCtx_ || !inFrame_ || !outFrame_ || !swsCtx_)
    {
        return;
    }

    // Make input frame writable
    if (av_frame_make_writable(inFrame_) < 0)
    {
        return;
    }

    // Copy Raylib frame to FFmpeg input frame in top-down order (no flip needed since LoadImageFromScreen does it)
    int srcStride = width_ * 4;
    for (int y = 0; y < height_; ++y)
    {
        std::memcpy(inFrame_->data[0] + y * inFrame_->linesize[0],
                    rgbaPixels + y * srcStride,
                    srcStride);
    }

    // Scale/convert image to YUV420P
    sws_scale(swsCtx_, inFrame_->data, inFrame_->linesize, 0, height_,
              outFrame_->data, outFrame_->linesize);

    outFrame_->pts = frameCount_++;

    // Send frame to encoder
    if (avcodec_send_frame(codecCtx_, outFrame_) < 0)
    {
        return;
    }

    // Read encoded packets
    AVPacket* pkt = av_packet_alloc();
    while (avcodec_receive_packet(codecCtx_, pkt) == 0)
    {
        av_packet_rescale_ts(pkt, codecCtx_->time_base, stream_->time_base);
        pkt->stream_index = stream_->index;
        av_interleaved_write_frame(fmtCtx_, pkt);
        av_packet_unref(pkt);
    }
    av_packet_free(&pkt);

    // Encode accumulated audio
    if (audioCodecCtx_ && swrCtx_ && audioFrame_)
    {
        int frameSize = audioCodecCtx_->frame_size > 0 ? audioCodecCtx_->frame_size : 1024;
        int samplesNeeded = frameSize * 2; // stereo interleaved

        while (true)
        {
            std::vector<float> localSamples;
            {
                std::lock_guard<std::mutex> lock(audioMutex_);
                if (audioQueue_.size() < (size_t)samplesNeeded)
                    break;
                localSamples.assign(audioQueue_.begin(), audioQueue_.begin() + samplesNeeded);
                audioQueue_.erase(audioQueue_.begin(), audioQueue_.begin() + samplesNeeded);
            }

            // Resample
            const uint8_t* inData[1] = { reinterpret_cast<const uint8_t*>(localSamples.data()) };
            int converted = swr_convert(swrCtx_,
                                        audioFrame_->data,
                                        frameSize,
                                        inData,
                                        frameSize);

            if (converted > 0)
            {
                audioFrame_->pts = audioSampleCount_;
                audioSampleCount_ += converted;

                // Send frame to audio encoder
                if (avcodec_send_frame(audioCodecCtx_, audioFrame_) == 0)
                {
                    AVPacket* audioPkt = av_packet_alloc();
                    while (avcodec_receive_packet(audioCodecCtx_, audioPkt) == 0)
                    {
                        av_packet_rescale_ts(audioPkt, audioCodecCtx_->time_base, audioStream_->time_base);
                        audioPkt->stream_index = audioStream_->index;
                        av_interleaved_write_frame(fmtCtx_, audioPkt);
                        av_packet_unref(audioPkt);
                    }
                    av_packet_free(&audioPkt);
                }
            }
        }
    }
}

void VideoRecorder::Pause()
{
    if (recording_)
    {
        paused_ = true;
    }
}

void VideoRecorder::Resume()
{
    if (recording_)
    {
        paused_ = false;
    }
}

void VideoRecorder::PushAudioSamples(const float* samples, size_t count)
{
    if (!recording_ || paused_) return;
    std::lock_guard<std::mutex> lock(audioMutex_);
    audioQueue_.insert(audioQueue_.end(), samples, samples + count);
}

void VideoRecorder::Stop()
{
    if (!recording_) return;

    // Flush video encoder
    if (codecCtx_)
    {
        avcodec_send_frame(codecCtx_, nullptr);
        AVPacket* pkt = av_packet_alloc();
        while (avcodec_receive_packet(codecCtx_, pkt) == 0)
        {
            av_packet_rescale_ts(pkt, codecCtx_->time_base, stream_->time_base);
            pkt->stream_index = stream_->index;
            av_interleaved_write_frame(fmtCtx_, pkt);
            av_packet_unref(pkt);
        }
        av_packet_free(&pkt);
    }

    // Flush audio encoder
    if (audioCodecCtx_)
    {
        avcodec_send_frame(audioCodecCtx_, nullptr);
        AVPacket* pkt = av_packet_alloc();
        while (avcodec_receive_packet(audioCodecCtx_, pkt) == 0)
        {
            av_packet_rescale_ts(pkt, audioCodecCtx_->time_base, audioStream_->time_base);
            pkt->stream_index = audioStream_->index;
            av_interleaved_write_frame(fmtCtx_, pkt);
            av_packet_unref(pkt);
        }
        av_packet_free(&pkt);
    }

    // Write trailer
    if (fmtCtx_)
    {
        av_write_trailer(fmtCtx_);
    }

    Cleanup();
    recording_ = false;
    paused_ = false;
}

void VideoRecorder::Play()
{
    if (filename_.empty()) return;

#ifdef _WIN32
    ShellExecuteA(nullptr, "open", filename_.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
    std::string cmd = "xdg-open \"" + filename_ + "\" &";
    std::system(cmd.c_str());
#endif
}

void VideoRecorder::Cleanup()
{
    if (swsCtx_)
    {
        sws_freeContext(swsCtx_);
        swsCtx_ = nullptr;
    }
    if (inFrame_)
    {
        av_frame_free(&inFrame_);
        inFrame_ = nullptr;
    }
    if (outFrame_)
    {
        av_frame_free(&outFrame_);
        outFrame_ = nullptr;
    }
    if (codecCtx_)
    {
        avcodec_free_context(&codecCtx_);
        codecCtx_ = nullptr;
    }
    
    // Audio cleanup
    if (swrCtx_)
    {
        swr_free(&swrCtx_);
        swrCtx_ = nullptr;
    }
    if (audioFrame_)
    {
        av_frame_free(&audioFrame_);
        audioFrame_ = nullptr;
    }
    if (audioCodecCtx_)
    {
        avcodec_free_context(&audioCodecCtx_);
        audioCodecCtx_ = nullptr;
    }

    if (fmtCtx_)
    {
        if (!(fmtCtx_->oformat->flags & AVFMT_NOFILE) && fmtCtx_->pb)
        {
            avio_closep(&fmtCtx_->pb);
        }
        avformat_free_context(fmtCtx_);
        fmtCtx_ = nullptr;
    }
    stream_ = nullptr;
    audioStream_ = nullptr;
}
