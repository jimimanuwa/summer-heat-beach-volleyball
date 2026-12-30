// crowd.c -- the public: a few animated models are drawn to textures, which all the billboards share
//
// The word "originators" is from an allocation tag. The other names are invented unless noted. An originator
// is a model ("crowd_skin_%s.skn") and the billboards that show it ("crowd_pos%d_%s.spr"): they are joined by
// the name.

#include "crowd.h"
#include "camera.h"
#include "cull.h"
#include "game.h"
#include "libc.h"
#include "mem.h"
#include "random.h"
#include "rdr.h"

#define MAX_ANIMS           16
#define BLEND_FRAMES        16
#define TEXTURE_SIZE        256

typedef struct {
    sSkin      *skin;
    sAnimState  state;
    sAnimState  oldState;                   // that it comes from, while it changes
    sMat33      rot;
    sBbSet     *sprite;
    u8          unkBC[4];
    sSkelPose   pose;
    sVec3       center;
    char        name[32];
} sOriginator;

typedef struct {
    u32          numOriginators;
    sOriginator *originators;
    u32          numAnims;
    sAnim       *anims[MAX_ANIMS];
    sSkel       *skel;
    int          time;
} sCrowd;

static void Crowd_UpdatePose(sSkelPose *pose, sOriginator *originator);

sVec3 gCrowdCamPosition;

sCrowd *g_crowd;

/* Allocates the crowd, with room for so many originators, all of them empty. */
void Crowd_Init(u32 numOriginators) {
    u32 size;

    g_crowd = Mem_Malloc(sizeof(sCrowd), "Crowd Global");
    memset(g_crowd, 0, sizeof(sCrowd));
    size = numOriginators * sizeof(sOriginator);
    g_crowd->originators = Mem_Malloc(size, "Crowd Originators");
    memset(g_crowd->originators, 0, size);
    g_crowd->numOriginators = numOriginators;
    g_crowd->numAnims = 0;
}

/* Frees the crowd. (prototype name) */
void VB_Crowd_Clear(void) {
    if (g_crowd) {
        Mem_Free(g_crowd->originators);
        Mem_Free(g_crowd);
        g_crowd = NULL;
    }
}

/* Gives a model to the originators of its name, or else to a free one, which takes the name. Cuts the
   extension off `name`. */
void Crowd_AddSkin(sSkin *skin, char *name) {
    int isKnown = FALSE;
    u32 i = 0;

    if (g_crowd) {
        char *extension = strstr(name, ".");

        if (extension) {
            *extension = '\0';
        }
        for (; i < g_crowd->numOriginators
               && (g_crowd->originators[i].skin || g_crowd->originators[i].sprite); i++) {
            if (strcmp(g_crowd->originators[i].name, name) == 0) {
                isKnown = TRUE;
                g_crowd->originators[i].skin = skin;
            }
        }
        if (!isKnown) {
            // BUG: if none of them is free, this writes past the end of the originators.
            g_crowd->originators[i].skin = skin;
            strcpy(g_crowd->originators[i].name, name);
        }
    }
}

/* Gives the billboards of a file to the originator of the same name, less the extension, which it cuts off
   `name`. If that one has billboards already, a free originator takes these and shares its model; if there
   is no such name, the free one has no model. Either way it gets no name. */
void Crowd_AddSprite(sBbSet *sprite, char *name) {
    sSkin *skin = NULL;
    int isFound = FALSE;
    int isDone = FALSE;
    u32 i = 0;

    if (g_crowd) {
        char *extension = strstr(name, ".");

        if (extension) {
            *extension = '\0';
        }
        while (!isDone) {
            if (i >= g_crowd->numOriginators) {
                isDone = TRUE;
                isFound = FALSE;
            } else if (g_crowd->originators[i].name[0] == '\0') {
                if (!g_crowd->originators[i].sprite) {
                    g_crowd->originators[i].skin = skin;
                    isDone = TRUE;
                    isFound = TRUE;
                }
            } else if (strcmp(g_crowd->originators[i].name, name) == 0) {
                if (!g_crowd->originators[i].sprite) {
                    isDone = TRUE;
                    isFound = TRUE;
                } else {
                    skin = g_crowd->originators[i].skin;
                }
            }
            if (!isDone) {
                i++;
            }
        }
        if (isFound) {
            u32 j;

            g_crowd->originators[i].sprite = sprite;
            for (j = 0; j < sprite->numBatches; j++) {
                sprite->batches[j].texture = &gRdrRenTexMgr.texture;
            }
        }
    }
}

/* Adds an animation that the models may be given. After the first MAX_ANIMS it does nothing. */
void Crowd_AddAnim(sAnim *anim) {
    if (g_crowd) {
        if (g_crowd->numAnims != MAX_ANIMS) {
            g_crowd->anims[g_crowd->numAnims++] = anim;
        }
    }
}

void Crowd_SetSkel(sSkel *skel) {
    if (g_crowd) {
        g_crowd->skel = skel;
    }
}

/* Gives another animation to those whose animation is about to end. */
void Crowd_Update(int time) {
    u32 i = 0;

    if (g_crowd) {
        g_crowd->time = time;
        for (; i < g_crowd->numOriginators; i++) {
            sOriginator *originator = &g_crowd->originators[i];

            if (originator->state.anim) {
                if (originator->state.nextFrame > originator->state.anim->numFrames - BLEND_FRAMES) {
                    if (g_crowd->numAnims) {
                        u32 anim = g_crowd->numAnims < 2 ? 0
                                                         : Random_GetUnsignedRange(0, g_crowd->numAnims - 1);

                        originator->oldState = originator->state;
                        AnimState_Init(&originator->state, g_crowd->anims[anim], g_crowd->skel);
                        originator->state.startTime = time;
                        originator->state.frame = 0;
                        originator->state.nextFrame = 0;
                        AnimState_Replace(&originator->oldState, &originator->state, time, 0, BLEND_FRAMES);
                    }
                }
            }
        }
    }
}

/* Draws the crowd: the model of each one into a texture, and then a billboard with it. Half of the models
   move in each frame. The arguments are not used. */
void Crowd_Draw(const sVec3 *unkArg0, const sMat33 *unkArg1) {
    static int drawsBillboards = 1;
    static int drawsModels = 1;
    static int skipsThoseBehind = 1;
    static u32 crowd_alpha_ref = 126;       // g_rdr.alphaRef while the crowd is drawn (prototype name)
    static u32 frame;
    u32 i;

    if (g_crowd) {
        u8 oldAlphaRef = g_rdr.alphaRef;

        frame++;
        g_rdr.alphaRef = crowd_alpha_ref;
        Rdr_RenTexStartAll(4, TEXTURE_SIZE, TEXTURE_SIZE);
        for (i = 0; i < g_crowd->numOriginators; i++) {
            sOriginator *originator = &g_crowd->originators[i];

            if (originator->sprite) {
                sVec3 direction;

                Vec3_Subtract(&direction, &originator->center, &g_camera->pos);
                Vec3_NormalizeFast(&direction);
                if (skipsThoseBehind && Vec3_Dot(&direction, &g_camera->rot.rows[2]) < -0.3f) {
                    continue;
                }
                if (Cull_TestSphere(&originator->center, originator->sprite->radius)) {
                    if ((frame & 1) == (i & 1)) {
                        Crowd_UpdatePose(&originator->pose, originator);
                    }
                    if (drawsModels) {
                        Skin_DrawToTexture(originator->skin, &originator->pose, g_crowd->skel);
                    }
                    if (drawsBillboards) {
                        Bb_Draw(originator->sprite, &g_mat33Identity, &g_vec3Zero);
                    }
                }
            }
        }
        g_rdr.alphaRef = oldAlphaRef;
        Rdr_RenTexEndAll();
    }
}

/* Puts the animations of the crowd `delta` ms later, for a clock that has jumped. */
void Crowd_ShiftTime(int delta) {
    if (g_crowd) {
        u32 i;

        g_crowd->time = delta;              // BUG: `+=` was meant. It is wrong until the next Crowd_Update()
        for (i = 0; i < g_crowd->numOriginators; i++) {
            sOriginator *originator = &g_crowd->originators[i];

            if (originator->state.anim) {
                originator->state.blendStartTime += delta;
                originator->state.startTime += delta;
                originator->state.blendEndTime += delta;
                originator->state.endTime += delta;
                originator->oldState.blendStartTime += delta;
                originator->oldState.startTime += delta;
                originator->oldState.blendEndTime += delta;
                originator->oldState.endTime += delta;
            }
        }
    }
}

/* Poses a model for g_crowd->time, at sBbSet.center of its billboards. While it changes from one animation to
   another it blends the two, and forgets the old one after BLEND_FRAMES frames of the new one. Without an
   animation the pose stays as it was. */
static void Crowd_UpdatePose(sSkelPose *pose, sOriginator *originator) {
    sVec3 *pos = &originator->sprite->center;

    if (originator->oldState.anim) {
        if ((originator->state.frame + originator->state.fraction) / BLEND_FRAMES > 1.0f) {
            originator->oldState.anim = NULL;
            Anim_Pose(pose, &originator->state, g_crowd->time, pos, &originator->rot, TRUE);
        } else {
            Anim_PoseChange(pose, &originator->oldState, &originator->state, g_crowd->time, pos,
                            &originator->rot, pos, &originator->rot, TRUE);
        }
    } else if (originator->state.anim) {
        Anim_Pose(pose, &originator->state, g_crowd->time, pos, &originator->rot, TRUE);
    }
}

// A turn about the vertical whose third row is (x, 0, z), which has to be of length 1
static inline void Crowd_SetHeading(sMat33 *rot, f32 x, f32 z) {
    rot->m[0][0] = z;
    rot->m[0][1] = 0.0f;
    rot->m[0][2] = -x;
    rot->m[1][0] = 0.0f;
    rot->m[1][1] = 1.0f;
    rot->m[1][2] = 0.0f;
    rot->m[2][0] = x;
    rot->m[2][1] = 0.0f;
    rot->m[2][2] = z;
}

/* Starts an animation for each originator that has its two files, and counts them. */
void Crowd_FinishLoading(void) {
    if (g_crowd) {
        u32 i = 0;

        // BUG: `i` is tested last, so if all of them have both files, this reads past the end.
        while (g_crowd->originators[i].skin && g_crowd->originators[i].sprite
               && i < g_crowd->numOriginators) {
            sOriginator *originator = &g_crowd->originators[i];
            u32 anim = g_crowd->numAnims < 2 ? 0 : Random_GetUnsignedRange(0, g_crowd->numAnims - 1);
            sVec3 direction;
            f32 nearest;
            u32 j;

            AnimState_Init(&originator->state, g_crowd->anims[anim], g_crowd->skel);
            originator->state.startTime = g_crowd->time;
            AnimState_SetRate(&originator->state, (Random_GetFloat() - 0.5f) * 5.0f + 30.0f);
            originator->oldState.anim = NULL;
            i++;

            // It looks at the middle of the court
            direction = originator->sprite->center;
            direction.y = 0.0f;
            Vec3_NormalizeFast(&direction);
            Crowd_SetHeading(&originator->rot, direction.x, direction.z);

            // The model is drawn as the nearest of the billboards
            originator->center = originator->sprite->center;
            nearest = Vec3_GetLengthSquared(&originator->sprite->center);
            for (j = 0; j < originator->sprite->unk10; j++) {
                sVec3 *pos = &originator->sprite->positions[j * 4].xyz;
                f32 distanceSquared = Vec3_GetLengthSquared(pos);

                if (distanceSquared < nearest) {
                    originator->sprite->center = *pos;
                    nearest = distanceSquared;
                }
            }
        }
        g_crowd->numOriginators = i;
    }
}

/* Adds what the models and their billboards need to `sizes`. Only after Crowd_FinishLoading(), which ends the
   list at the first originator that lacks one of the two. */
void Crowd_AddSizes(sRdrMemSizes *sizes) {
    if (g_crowd) {
        u32 i;

        for (i = 0; i < g_crowd->numOriginators; i++) {
            sOriginator *originator = &g_crowd->originators[i];

            Bb_AddSize(originator->sprite, sizes);
            Skin_AddSize(originator->skin, sizes);
        }
    }
}
