#ifndef RENDERARROW_H
#define RENDERARROW_H

#include "Render.h"

class EntityArrow;

class RenderArrow : public Render {
public:
    RenderArrow();

    void renderArrow(EntityArrow* entityArrow, double d, double d1, double d2, float f, float f1);

    virtual void doRender(Entity* entity, double d, double d1, double d2, float f, float f1) override;

protected:
    // from Mojang 1.16.5 ArrowRenderer.getTextureLocation: each arrow kind
    // binds its own texture (same 32x32 layout).
    virtual void bindArrowTexture();

private:
};

// from Mojang 1.16.5 SpectralArrowRenderer: the arrow model with
// textures/entity/projectiles/spectral_arrow.png (newfeatures.pak).
class RenderSpectralArrow : public RenderArrow {
protected:
    void bindArrowTexture() override;
};

#endif