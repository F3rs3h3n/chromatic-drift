#pragma once
#include "PcmWave.h"
#include "ofMediaFoundationSoundPlayer.h"

// Keep OF's playback controls and XAudio2 clock. Supply PCM directly because
// OF's fixed-size WAVEFORMATEX cannot hold a WAVE_FORMAT_EXTENSIBLE header.
class PcmPlayer final : public ofMediaFoundationSoundPlayer {
public:
    bool load(const std::filesystem::path& path, bool stream = false) override;
    void play() override;
    int64_t position() const;
    AudioView audio() const;
    float getPosition() const override;

private:
    uint64_t origin = 0;
};
