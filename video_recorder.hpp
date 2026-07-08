#pragma once

#include <string>
#include <vector>
#include <mutex>

// Forward declarations of FFmpeg types to avoid exposing complex includes in header
struct AVFormatContext;
struct AVCodecContext;
struct AVStream;
struct AVFrame;
struct SwsContext;
struct SwrContext;

class VideoRecorder
{
public:
    VideoRecorder();
    ~VideoRecorder();

    bool Start(const std::string& filename, int width, int height, int fps);
    void RecordFrame(const unsigned char* rgbaPixels);
    void PushAudioSamples(const float* samples, size_t count);
    void Pause();
    void Resume();
    void Stop();
    void Play();

    bool IsRecording() const { return recording_; }
    bool IsPaused() const { return paused_; }
    std::string GetLastFilename() const { return filename_; }

private:
    bool recording_ = false;
    bool paused_ = false;
    std::string filename_;
    int width_ = 0;
    int height_ = 0;
    int fps_ = 0;
    long long frameCount_ = 0;

    AVFormatContext* fmtCtx_ = nullptr;
    AVCodecContext* codecCtx_ = nullptr;
    AVStream* stream_ = nullptr;
    AVFrame* inFrame_ = nullptr;
    AVFrame* outFrame_ = nullptr;
    SwsContext* swsCtx_ = nullptr;

    // Audio encoding fields
    AVStream* audioStream_ = nullptr;
    AVCodecContext* audioCodecCtx_ = nullptr;
    SwrContext* swrCtx_ = nullptr;
    AVFrame* audioFrame_ = nullptr;
    long long audioSampleCount_ = 0;

    std::vector<float> audioQueue_;
    std::mutex audioMutex_;

    void Cleanup();
};
