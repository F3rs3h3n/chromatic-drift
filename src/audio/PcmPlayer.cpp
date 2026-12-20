#include "ofMain.h"
#include "PcmPlayer.h"
#include <stdexcept>
#include <utility>

bool PcmPlayer::load(const std::filesystem::path& path, bool stream) {
    if (stream) return ofMediaFoundationSoundPlayer::load(path, true);
    unload();
    PcmWave wave;
    try {
        wave = readPcmWave(path);
    } catch (const std::runtime_error&) {
        // Retain the platform decoder for other supported WAV codecs.
        return ofMediaFoundationSoundPlayer::load(path);
    }
    const auto pcm = wave.view();
    mBuffer = std::move(wave.samples);
    mWaveFormatEx = {WAVE_FORMAT_PCM, WORD(pcm.channels), DWORD(pcm.rate),
        DWORD(pcm.rate * pcm.stride), WORD(pcm.stride), WORD(8 * pcm.bytes), 0};
    IXAudio2SourceVoice* voice = nullptr;
    if (!sXAudio2 || mBuffer.size() > XAUDIO2_MAX_BUFFER_BYTES ||
        FAILED(sXAudio2->CreateSourceVoice(&voice, &mWaveFormatEx))) {
        unload();
        return false;
    }
    mVoice.reset(voice);
    mNumChannels = mWaveFormatEx.nChannels;
    mSampleRate = mWaveFormatEx.nSamplesPerSec;
    mBytesPerSample = static_cast<unsigned char>(pcm.bytes);
    mTotalNumFrames = pcm.frames;
    mDurationSeconds = double(pcm.frames) / pcm.rate;
    mDurationMS = static_cast<unsigned int>(mDurationSeconds * 1000.0);
    mNumSamplesStored = 0;
    mBCanSeek = mBLoaded = true;
    return true;
}

int64_t PcmPlayer::position() const {
    XAUDIO2_VOICE_STATE state{};
    if (mVoice) mVoice->GetState(&state);
    return state.SamplesPlayed >= origin ? state.SamplesPlayed - origin : 0;
}

void PcmPlayer::play() {
    XAUDIO2_VOICE_STATE state{};
    if (mVoice) mVoice->GetState(&state);
    origin = state.SamplesPlayed;
    ofMediaFoundationSoundPlayer::play();
}

AudioView PcmPlayer::audio() const {
    const int stride = mWaveFormatEx.nBlockAlign;
    if (!stride) return {};
    return {mBuffer.data(), int64_t(mBuffer.size() / stride), int(mWaveFormatEx.nSamplesPerSec),
        mWaveFormatEx.nChannels, stride, mWaveFormatEx.wBitsPerSample / 8};
}

float PcmPlayer::getPosition() const {
    const auto frames = audio().frames;
    return frames ? static_cast<float>(position()) / frames : 0.0f;
}
