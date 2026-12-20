#pragma once
#include "ofMain.h"
#include "rendering/OfflineExport.h"
#include <atomic>

class PcmPlayer;

class ofApp : public ofBaseApp {
public:
    explicit ofApp(ExportSettings options);
    void setup() override;
    void update() override;
    void draw() override;
    void exit() override;
    void keyPressed(int key) override;
    void dragEvent(ofDragInfo dragInfo) override;
    static std::atomic_bool cancelRequested;

private:
    std::shared_ptr<PcmPlayer> player;
    std::unique_ptr<SceneRenderer> preview;
    ofMesh hudShade;
    ofJson preset;
    ExportSettings settings;
    // Remember V separately for each scene. Fireflies draws its own dotted trails.
    LightSettings alternateLight{0.16f, 1.0f, 1.0f, 0.0f};
    LightSettings marblingLight{0.0f, 1.0f, 1.0f, 0.0f};
    std::unique_ptr<OfflineExport> job;
    bool batch = false, paused = false, showHud = true;
    int intensitySteps = 10;
    std::string status = "Drop a WAV file or press O to open.";
    std::string fileName;

    std::unique_ptr<IScene> createScene(const std::filesystem::path& track) const;
    void swapLighting(const std::filesystem::path& track);
    void loadAudio(const std::filesystem::path& path);
    void beginExport();
    void endExport(const std::string& message, int result);
    void drawHud();
};
