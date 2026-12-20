#pragma once

struct LightSettings {
    float bloomStrength = 0.85f;
    float bloomRadius = 1.0f;
    float exposure = 1.0f;
    float trailSeconds = 0.65f;
};

// Values shared across scenes. An export takes its own snapshot.
struct SceneControls {
    float intensity = 1.0f;
    float seed = 27.63f;
    float kickSensitivity = 1.0f;
    LightSettings light;
};
