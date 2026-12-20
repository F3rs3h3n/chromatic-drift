#pragma once
#include "Ribbons.h"
#include <filesystem>
#include <future>
#include <memory>
#include <vector>

// Preview and export analyze the same PCM bytes. The view borrows samples.
AudioView readPcmWave(const std::filesystem::path& path, std::vector<uint8_t>& samples);

struct ExportSettings {
    std::filesystem::path input, output;
    int width = 3840, height = 2160, fps = 60;
    float intensity = 1.0f, seed = 27.63f;
    float trailSeconds = 0.65f;
    bool cpu = false;
    std::string format() const;
};

// The GL thread produces frames. At most one previous RGBA buffer is in transit.
class OfflineExport {
public:
    explicit OfflineExport(ExportSettings settings);
    ~OfflineExport();
    void start();
    bool tick(); // true only after FFmpeg exits successfully and the MP4 is published
    void drawProgress(int width, int height);
    int progress() const;
    const ExportSettings& settings() const { return config; }

private:
    class Encoder;
    ExportSettings config;
    Ribbons scene;
    std::vector<uint8_t> samples;
    AudioView audio;
    ofFbo target;
    ofPixels pixels[2];
    std::unique_ptr<Encoder> encoder;
    std::future<bool> writing;
    int64_t frame = 0, total = 0;
    bool prepared = false;
    bool closing = false;
    void renderFrame();
};
