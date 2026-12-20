#include "FireflyMotion.h"
#include <algorithm>
#include <cmath>

namespace {
float curve(float lo, float hi, float x) {
    const float u = std::clamp((x-lo)/(hi-lo),0.f,1.f);
    return u*u*(3-2*u);
}

float band(const AudioFeatures& a, float low, float high) {
    if (a.hzPerBin<=0) return 0;
    const int first = std::max(1,int(std::ceil(low/a.hzPerBin)));
    const int last = std::min(AudioFeatures::BinCount,int(std::ceil(high/a.hzPerBin)));
    float power = 0;
    // AudioAnalyzer exposes attack/release filtered linear amplitudes,
    // before its per-band peak normalizer.
    for (int i=first; i<last; ++i) power += a.spectrum[i]*a.spectrum[i];
    return std::sqrt(power);
}

template<size_t N>
void push(std::array<FireflyMotion::Event,N>& events, float power, float x, float z) {
    std::move_backward(events.begin(),events.end()-1,events.end());
    events.front() = {0,power,x,z};
}
}

void FireflyMotion::advance(const AudioFeatures& a, float dt, float t, const Mix& mix, float treble) {
    auto smooth = [dt](float& v,float target,float tau) {
        v += (target-v)*(1-std::exp(-dt/tau));
    };
    const float tail = 1-curve(353.8f,356.2f,t);
    const float gate = curve(.035f,.24f,a.shortEnergy)*tail;
    const float low = band(a,30,140);
    const float lower = band(a,140,1000);
    const float upper = band(a,1000,4000);
    const float top = treble>0 ? band(a,6000,16000) : 0;
    const float heavy = curve(210,215,t)*(1-curve(225.85f,226.4f,t));
    const float drop = curve(226.15f,226.4f,t)*(1-curve(255.9f,256.6f,t));
    const float load = gate*curve(.105f,.77f,low)*(1-.86f*drop);
    smooth(bass,load,load>bass ? .094f : .19f+.28f*heavy-.135f*drop);

    smooth(body,lower,.29f);
    smooth(presence,upper,.29f);
    smooth(normalBody,lower,3.6f);
    smooth(normalPresence,upper,3.6f);
    // Subtract each band's own moving baseline. Neither band estimates pitch.
    const float balance = (presence-normalPresence)/std::max(.16f,normalPresence)
                        -(body-normalBody)/std::max(.22f,normalBody);
    smooth(split,gate*std::tanh(3.7f*balance)*mix.phrase,.072f);
    smooth(mid,gate*curve(.19f,.99f,body+presence),.14f);

    // Hold the preceding 6-16 kHz reference through the bright passage.
    // The fast path can fray an edge, only sustained energy can unlock it.
    smooth(highQuick,top,.022f);
    smooth(highLong,top,.30f);
    if (t<264.f) smooth(highBase,top,4.f);
    const float ref = std::max(.072f,highBase);
    const float fastRise = curve(1.04f,1.72f,highQuick/ref)*curve(.102f,.177f,highQuick);
    const float sustained = curve(1.08f,1.53f,highLong/ref)*curve(.105f,.154f,highLong);
    fast = gate*fastRise;
    smooth(held,gate*sustained,sustained>held ? .102f : .57f);
    freedom = t>=264.f ? std::clamp((.34f*fast+.82f*held)*treble,0.f,1.f) : 0;
    const float fine = gate*curve(.042f,.196f,top)*mix.detail*treble;
    smooth(high,std::min(1.35f,fine),fine>high ? .016f : .106f);
    // The warm sky reads a whole phrase. Bass sustain and individual
    // transients keep driving the foreground on the original short clocks.
    smooth(phraseBalance,split,1.35f);
    smooth(air,high,2.05f);
    const float sun = curve(-.56f,.62f,phraseBalance+.96f*(air-.48f));
    smooth(daylight,gate*sun,.59f);

    const float edge = curve(.008f,.072f,top-highQuick)*treble;
    const float phraseAttack = curve(.035f,.204f,upper-previousPresence);
    smooth(previousPresence,upper,.092f);

    sinceNote += dt;
    sinceHit += dt;
    for (auto& h : hits) h[0] += dt;
    for (auto& n : notes) n[0] += dt;
    accent *= std::exp(-dt/.115f);
    const float flux = curve(1.65f,6.25f,a.spectralFlux);
    if (gate>.04f && sinceNote>.087f && (a.transient || edge>.62f || phraseAttack>.69f)) {
        const float tone = std::clamp(.62f*edge+.38f*curve(.06f,.21f,top)*treble,0.f,1.f);
        const float strength = gate*mix.detail*(.19f+.31f*flux+.28f*phraseAttack+.36f*tone);
        if (strength>.10f) {
            ++note;
            const float place = std::fmod(.381966f*note+.13f*tone+.21f,1.f);
            push(notes,std::min(strength,1.3f),place,tone);
            accent = std::max(accent,strength);
            sinceNote = 0;
        }
    }
    if (a.kickOnset && gate>.06f) {
        // Measure the first few hops of this one hit, without duplicating it.
        const float recovery = curve(.20f,1.08f,sinceHit);
        const float punch = .23f+.22f*a.kick+.13f*flux+.35f*recovery;
        const float place = .48f+.115f*std::sin(++beat*2.399963f);
        push(hits,gate*mix.impact*punch,place,.5f+.49f*std::cos(beat*1.813f));
        cameraPower = .95f*recovery+.13f*flux;
        sinceHit = 0;
    }
    if (sinceHit<.038f && hits[0][1]>0) {
        const float peak = curve(.405f,.89f,a.subBass);
        hits[0][1] = std::max(hits[0][1],gate*mix.impact*(.23f+.35f*peak+.31f*a.kick));
        cameraPower = std::max(cameraPower,.70f*peak+.30f*a.kick);
    }

    // A new impact replaces the camera impulse. Earlier folds continue
    // to travel independently. No camera energy is accumulated.
    const float angle = 2.399963f*beat;
    // Add a short response for lighter kicks, without stacking impulses
    // or changing the amplitude and decay of the main recoil.
    const float mainKick = curve(.68f,1.01f,cameraPower)*(1-curve(.019f,.142f,sinceHit));
    const float tap = .34f*curve(.36f,.66f,cameraPower)*(1-curve(.014f,.098f,sinceHit));
    const float shock = .074f*mix.shake*std::max(mainKick,tap)*
        std::cos(40.f*(sinceHit-.012f))*(1-drop)*tail;
    shakeX = shock*std::copysign(.78f+.22f*std::abs(std::cos(angle)),std::cos(angle));
    shakeY = .59f*shock*std::sin(angle);

    const float active = gate*(.18f+.36f*mid+.32f*bass+.14f*high);
    smooth(activity,active,active>activity ? .09f : .28f);
    const float tempo = .02f*gate+activity+.56f*accent;
    flow += dt*tempo*tail;
    weave += dt*(.011f*gate+.64f*mid+.55f*high+.39f*accent)*tail;
    overtake += dt*(1.34f*split+.19f*mid)*tail;
}
