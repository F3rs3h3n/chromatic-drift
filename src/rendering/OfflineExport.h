#pragma once
#include "ofMain.h"
#include "SceneRenderer.h"
#include <filesystem>
#include <future>
#include <memory>

struct ExportSettings {
    std::filesystem::path input, output;
    int width = 3840, height = 2160, fps = 60;
    SceneControls controls;
    bool cpu = false;
    std::string format() const;
};

// The GL thread produces frames. At most one previous RGBA buffer is in transit.
class OfflineExport {
public:
    OfflineExport(ExportSettings settings, std::unique_ptr<IScene> scene);
    ~OfflineExport();
    void start();
    bool tick(); // true only after FFmpeg exits successfully and the MP4 is published
    void drawProgress(int width, int height);
    int progress() const;
    const ExportSettings& settings() const { return config; }

private:
    class Encoder;
    ExportSettings config;
    SceneRenderer renderer;
    PcmWave wave;
    ofFbo target;
    ofPixels pixels[2];
    std::unique_ptr<Encoder> encoder;
    std::future<bool> writing;
    int64_t frame = 0, total = 0;
    bool prepared = false;
    bool closing = false;
    void renderFrame();
};
