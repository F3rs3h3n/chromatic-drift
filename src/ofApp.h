#pragma once
#include "ofMain.h"
#include "OfflineExport.h"
#include <atomic>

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
    class PcmPlayer;
    std::shared_ptr<PcmPlayer> player;
    Ribbons preview;
    ofMesh hudShade;
    ExportSettings settings;
    std::unique_ptr<OfflineExport> job;
    bool batch = false, paused = false, showHud = true;
    int intensitySteps = 10;
    std::string status = "Drop a WAV file or press O to open.";
    std::string fileName;

    void loadAudio(const std::filesystem::path& path);
    void beginExport();
    void endExport(const std::string& message, int result);
    void drawHud();
};
