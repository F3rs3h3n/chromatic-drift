#pragma once
#include "../audio/AudioFeatures.h"
#include "../common/SceneControls.h"
#include <cstdint>
#include <filesystem>

// References are borrowed for one call. dt is the hop duration in update()
// and the full elapsed frame time in endFrame(). All times are in seconds.
struct SceneStep {
    const AudioFeatures& audio;
    const SceneControls& controls;
    float dt, seconds, remaining;
    bool idle = false;
    // PCM frame at the center of the analysis window, before conversion to float.
    int64_t sample = 0;
    int sampleRate = 0;
};

class IScene {
public:
    virtual ~IScene() = default;
    virtual void loadTrack(const std::filesystem::path&) {}
    virtual void reset(const SceneControls& controls) = 0;
    // Stateful onset sequences can opt out of the preview catch-up shortcut.
    virtual bool needsEveryHop() const { return false; }
    virtual void update(const SceneStep& step) = 0;
    // Once per frame, including sample zero and frames with no new audio.
    virtual void endFrame(const SceneStep&) {}
    virtual void draw(int width, int height) = 0;
    virtual float drive() const { return 1.0f; } // Export progress log
};
