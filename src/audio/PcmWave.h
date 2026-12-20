#pragma once
#include <cstdint>
#include <filesystem>
#include <vector>

// Interleaved, little-endian integer PCM. Positions always count sample frames.
struct AudioView {
    const uint8_t* data = nullptr;
    int64_t frames = 0;
    int rate = 0, channels = 0, stride = 0, bytes = 0;
    bool valid() const;
};

// Owns one decoded track. Views are valid until samples is changed or freed.
struct PcmWave {
    std::vector<uint8_t> samples;
    int rate = 0, channels = 0, stride = 0, bytes = 0;
    AudioView view() const;
};

PcmWave readPcmWave(const std::filesystem::path& path);
