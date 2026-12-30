// fx.c -- the effects that draw the image of the frame over itself: glow and blur
//
// Every name is invented, after the files "fx_...", but those of the effects are the strings in their names.

#include "fx.h"
#include "libc.h"
#include "prim.h"
#include "rdr.h"

#define FX_ALL              0.99f           // more than this is all of it

static const char *fxNames[NUM_FX] = { "normal", "replay", "flyby", "pause", "blurback" };

static sFxFile *fxFiles[NUM_FX];
static sFxFile *currentFx;

eFx g_unpausedFx;

static void Fx_Apply(sFxFile *file);
static void Fx_Mix(sFxFile *from, sFxFile *to, f32 amount);

#define PACK(color)         Color_Pack((color).a, (color).r, (color).g, (color).b)

/* Keeps a file of the level that was loaded, for the effects that it is named after. */
void Fx_AddFile(sFxFile *file, const char *name) {
    eFx i;

    for (i = 0; i < NUM_FX; i++) {
        if (strstr(name, fxNames[i])) {
            fxFiles[i] = file;
        }
    }
}

/* Changes to another effect. */
void Fx_Set(eFx fx) {
    if (fx >= NUM_FX) {
        return;
    }
    if (fx == FX_NONE) {
        Fx_Apply(NULL);
        return;
    }
    if (fx != FX_PAUSE) {
        g_unpausedFx = fx;
    }
    if (currentFx != fxFiles[fx] || g_rdr.fsEffect.strength < 0.001f) {
        Fx_Apply(fxFiles[fx]);
    }
}

/* Goes from one effect to another: `amount` is what is left of the first one. */
void Fx_Blend(eFx from, eFx to, f32 amount) {
    if (from >= NUM_FX || to >= NUM_FX) {
        return;
    }
    if (from == FX_NONE || to == FX_NONE) {
        Fx_Apply(NULL);
        return;
    } else if (amount > FX_ALL) {
        Fx_Apply(fxFiles[from]);
        return;
    } else {
        Fx_Mix(fxFiles[from], fxFiles[to], amount);
    }
}

/* Forgets the files of the level. */
void Fx_Reset(void) {
    eFx i;

    for (i = 0; i < NUM_FX; i++) {
        fxFiles[i] = NULL;
    }
    currentFx = NULL;
}

/* Gives the renderer what a file says. */
static void Fx_Apply(sFxFile *file) {
    sRdrFSEffect *effect = &g_rdr.fsEffect;

    currentFx = file;
    if (file) {
        effect->isOff = FALSE;
        effect->isFromDisplay = file->isFromDisplay;
        effect->isBlurred = file->isBlurred;
        effect->isAdded = file->isAdded;
        effect->margin = file->margin;
        effect->strength = file->strength;
        effect->smallColors[0] = PACK(file->smallColors[0]);
        effect->smallColors[1] = PACK(file->smallColors[1]);
        effect->smallColors[2] = PACK(file->smallColors[2]);
        effect->smallColors[3] = PACK(file->smallColors[3]);
        effect->fillColor = Color_Pack(file->fillAlpha, 0, 0, 0);
        effect->blurColor = PACK(file->blurColor);
        effect->imageColor = PACK(file->imageColor);
        effect->subtractColors[0] = PACK(file->subtractColors[0]);
        effect->subtractColors[1] = PACK(file->subtractColors[1]);
        effect->subtractColors[2] = PACK(file->subtractColors[2]);
        effect->subtractColors[3] = PACK(file->subtractColors[3]);
        effect->isCoarse = FALSE;
    } else {
        effect->isOff = TRUE;
    }
}

#define MIX(member)         (from->member * amount + to->member * rest)
#define MIX_COLOR(color)    \
    Color_Pack(MIX(color.a), MIX(color.r), MIX(color.g), MIX(color.b))

/* Gives the renderer a mixture of two files. What does not mix is from the first one. */
static void Fx_Mix(sFxFile *from, sFxFile *to, f32 amount) {
    sRdrFSEffect *effect = &g_rdr.fsEffect;
    f32 rest = 1.0f - amount;

    if (amount > FX_ALL) {
        currentFx = to;                     // sic
    } else {
        currentFx = from;
    }
    if (from && to) {
        effect->isOff = FALSE;
        effect->isFromDisplay = from->isFromDisplay;
        effect->isBlurred = from->isBlurred;
        effect->isAdded = from->isAdded;
        effect->margin = MIX(margin);
        effect->strength = MIX(strength);
        effect->smallColors[0] = MIX_COLOR(smallColors[0]);
        effect->smallColors[1] = MIX_COLOR(smallColors[1]);
        effect->smallColors[2] = MIX_COLOR(smallColors[2]);
        effect->smallColors[3] = MIX_COLOR(smallColors[3]);
        effect->fillColor = Color_Pack(MIX(fillAlpha), 0, 0, 0);
        effect->blurColor = MIX_COLOR(blurColor);
        effect->imageColor = MIX_COLOR(imageColor);
        effect->subtractColors[0] = MIX_COLOR(subtractColors[0]);
        effect->subtractColors[1] = MIX_COLOR(subtractColors[1]);
        effect->subtractColors[2] = MIX_COLOR(subtractColors[2]);
        effect->subtractColors[3] = MIX_COLOR(subtractColors[3]);
        effect->isCoarse = FALSE;
    } else {
        effect->isOff = TRUE;
    }
}

/* Scales what the file says. */
void Fx_SetStrength(f32 strength) {
    sRdrFSEffect *effect = &g_rdr.fsEffect;

    if (currentFx) {
        effect->strength = strength * currentFx->strength;
    } else {
        effect->strength = strength;
    }
    if (effect->strength >= 1.0f) {
        effect->strength = 1.0f;
    }
    if (effect->strength <= 0.0f) {
        effect->strength = 0.0f;
    }
}

void Fx_Hide(void) {
    Fx_SetStrength(0.0f);
}

/* Nothing calls it. */
void Fx_Show(void) {
    Fx_SetStrength(1.0f);
}
