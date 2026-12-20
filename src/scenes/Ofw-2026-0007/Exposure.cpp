#include "Fireflies.h"
#include "Drawing.h"
#include <stdexcept>

namespace {
void allocate(ofFbo& target,int w,int h) {
    ofFboSettings settings;
    settings.width=w;
    settings.height=h;
    settings.internalformat=GL_RGBA16F;
    settings.textureTarget=GL_TEXTURE_2D;
    settings.useDepth=settings.useStencil=false;
    settings.minFilter=settings.maxFilter=GL_LINEAR;
    settings.wrapModeHorizontal=settings.wrapModeVertical=GL_CLAMP_TO_EDGE;
    target.allocate(settings);
    if (!target.isAllocated()) throw std::runtime_error("Cannot allocate Fireflies history");
}
}

void Fireflies::beginPlate(int w,int h) {
    if (plate.getWidth()!=w || plate.getHeight()!=h) {
        allocate(plate,w,h);
        const int width=std::min(864,w);
        for (auto& e : memory) {
            allocate(e.image,width,std::max(1,h*width/w));
            e.seconds=-1;
        }
        nextExposure=0;
        lastExposure=-1;
    }
    plate.begin();
}

void Fireflies::compositePlate() {
    // Select snapshots by audio time, never by the number of draws. A held
    // fragment refers to the sample *before* the hit even as the camera returns.
    auto previous = [&](double when) -> ofTexture& {
        Exposure* best=nullptr;
        for (auto& e : memory) {
            if (e.seconds<0 || e.seconds>=when || when-e.seconds>.84) continue;
            if (!best || e.seconds>best->seconds) best=&e;
        }
        return best ? best->image.getTexture() : plate.getTexture();
    };
    const auto& hit=sound.hits.front();
    const auto& note=sound.notes.front();
    const double hold = std::min(seconds,cues[cues.size()-2].seconds);
    const double beforeBeat = hold-std::min(.48f,hit[0]);
    const double beforeNote = hold-std::min(.22f,note[0]);
    fracture.begin();
    fracture.setUniformTexture("imageNow",plate.getTexture(),0);
    fracture.setUniformTexture("beforeBeat",previous(beforeBeat),1);
    fracture.setUniformTexture("beforeNote",previous(beforeNote),2);
    fracture.setUniformTexture("older",previous(hold-.52),3);
    fracture.setUniform1f("time",time);
    fracture.setUniform1f("freedom",sound.freedom);
    fracture.setUniform3f("effects",params.tearing,params.edgeLight*light,params.history);
    fracture.setUniform1f("tail",1-fireflies::ease(356.2f,361.58f,time));
    sendMotion(fracture);
    quad.draw();
    fracture.end();

    const int index=int(seconds*12.);
    if (time>=356.2f || lastExposure==index) return;
    auto& e=memory[nextExposure];
    e.image.begin();
    copy.begin();
    copy.setUniformTexture("imageNow",plate.getTexture(),0);
    quad.draw();
    copy.end();
    e.image.end();
    e.seconds=seconds;
    lastExposure=index;
    nextExposure=(nextExposure+1)%int(memory.size());
}
