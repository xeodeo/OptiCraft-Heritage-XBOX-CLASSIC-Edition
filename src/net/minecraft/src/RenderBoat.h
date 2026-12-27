#ifndef RENDERBOAT_H
#define RENDERBOAT_H

#include "Render.h"

class EntityBoat;
class ModelBase;

class RenderBoat : public Render {
public:
    RenderBoat();
    ~RenderBoat() override;

    void renderBoat(EntityBoat* entityBoat, double d, double d1, double d2, float f, float f1);
    // The 1.6.4 boat, when the modern texture is not in the data (old assets.pak).
    void renderLegacyBoat(EntityBoat* entityBoat, double d, double d1, double d2, float f, float f1);

    virtual void doRender(Entity* entity, double d, double d1, double d2, float f, float f1) override;

    // Java 1.16.5 water mask of the modern boats drawn this frame, called by
    // RenderGlobal::renderEntities (discard at the start, flush at the end).
    static void discardWaterPatches();
    static void flushWaterPatches();

protected:
    bool modernTextureAvailable();
    ModelBase* modelBoat;
};

#endif