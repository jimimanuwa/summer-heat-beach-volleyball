// vbpart.c -- moves particles held together by springs: the net, and hair and cloth of the characters
//
// The prefix is from the allocation tags. Function names are invented unless noted. The rest of what a system
// needs is in vbsystem.c.

#include "common.h"
#include "libc.h"
#include "mat.h"
#include "spr.h"
#include "vbpart.h"
#include "vec.h"
#include "vu0asm.h"
#include "sdk/eekernel.h"

#define SECONDS_PER_MS          0.001f
#define QUADWORD                __attribute__((aligned(16)))
#define NUM_WAVES               16
#define WAVE_HEIGHT             0.25f
#define SWAY_X_PERIOD           1600                // in ms
#define SWAY_X_SWELL_PERIOD     10000               // in ms: the width itself goes up and down
#define SWAY_X_WIDTH            0.04f

#define SCRATCH_MAX_PARTICLES   341

// The scratchpad while a system is updated. The normals are there only when all of it fits.
typedef struct {
    sVBParticle particles[SCRATCH_MAX_PARTICLES];
    sVec3Quad   normals[SCRATCH_MAX_PARTICLES];
} sVBScratch;

#define SCRATCH                 ((sVBScratch *)SCRATCHPAD)

static void VBPart_Move(sVBParticleSystem *system, const sVec3 *pos, const sMat33 *rot, u32 time);
static void VBPart_Constrain(sVBParticleSystem *system);

sVec3Quad g_partPreviousShare QUADWORD = { { -0.98f, -0.98f, -0.98f } };
sVec3Quad g_partCurrentShare QUADWORD = { { 1.98f, 1.98f, 1.98f } };
sVec3Quad g_partDefaultNormal QUADWORD = { { 0.0f, 0.0001f, 0.0f }, -1.0f };
sVec4     g_partHalf QUADWORD = { 0.5f, 0.5f, 0.5f, 0.5f };
u32       g_partWavePeriods[NUM_WAVES] = {
    1000, 800, 700, 1200, 1500, 800, 2000, 1100, 800, 1600, 1200, 900, 1400, 600, 900, 800
};
f32 g_waveHeights[NUM_WAVES] = {                    // nothing reads it
    0.25f, 0.15f, 0.23f, 0.2f, 0.1f, 0.08f, 0.18f, 0.11f,
    0.2f, 0.22f, 0.19f, 0.09f, 0.14f, 0.23f, 0.16f, 0.24f
};
sVec4     g_partGravity QUADWORD;
sVec4     g_partWind QUADWORD;
sVec4     g_partStepSquared QUADWORD;
f32       g_partWaves[NUM_WAVES];

/* Loads what the macros of the particles leave in VU0. (invented name) */
static inline void VBPart_LoadConstants(void) {
    VU0_LOAD_PART_CONSTANTS(&g_partGravity, &g_partWind, &g_partStepSquared, &g_partPreviousShare,
                            &g_partCurrentShare, &g_partDefaultNormal, &g_partHalf);
}

/* Puts the next position of a particle in the place of the older of its two last ones. The wind pushes it
   along its normal. (invented name) */
static inline void VBPart_StepInWind(sVec3Quad *older, const sVec3Quad *last, const sVec3Quad *normal) {
    VU0_PART_LOAD_POSITIONS(older, last);
    VU0_PART_LOAD_NORMAL(normal);
    VU0_PART_MOVE_IN_WIND(older);
}

/* The same without wind. (invented name) */
static inline void VBPart_Step(sVec3Quad *older, const sVec3Quad *last) {
    VU0_PART_LOAD_POSITIONS(older, last);
    VU0_PART_MOVE(older);
}

/* Finds a normal, of length 1, at right angles to two edges. (invented name) */
static inline void VBPart_FindNormal(sVec3Quad *normal, const sVec3Quad *edge1, const sVec3Quad *edge2) {
    VU0_PART_LOAD_EDGES(edge1, edge2);
    VU0_PART_CROSS();
    VU0_PART_LENGTH();
    VU0_PART_STORE_NORMALIZED(normal);
}

/* Pulls the two ends of a spring to its length, and leaves the way from one to the other in `way`. An end
   whose `free` is negative is fixed. (invented name) */
static inline void VBPart_PullSpring(sVec3Quad *end1, sVec3Quad *end2, sVec3Quad *way, int free1, int free2,
                                     f32 length) {
    VU0_PART_PULL_SPRING(end1, end2, way, length, free1, free2);
}

/* Takes a system to a moment: its fixed particles go with `pos` and `rot`, and the others follow. */
void VBPart_Update(sVBParticleSystem *system, const sVec3 *pos, const sMat33 *rot, u32 time) {
    f32 elapsed = (time - system->time) * SECONDS_PER_MS;
    f32 step = elapsed * elapsed;

    if (system->time >= time) {
        system->time = time;
        return;
    }
    if (system->flags & VBPART_SWAPPED) {
        system->current = 0;
        system->previous = 1;
    } else {
        system->previous = 0;
        system->current = 1;
    }
    if (system->numParticles > VBPART_MAX_PARTICLES) {
        while (TRUE) {
            printf("\n>512 particles");
        }
    }
    Particle_AccumulateForces(system);
    Vec4_Set(&g_partStepSquared, step, step, step, step);
    Vec4_Copy(&g_partGravity, (sVec4 *)&system->gravity);
    Vec4_Copy(&g_partWind, (sVec4 *)&system->wind);
    VBPart_LoadConstants();
    if (!(system->flags & VBPART_FREE)) {
        VBPart_PlaceFixed(system, pos, rot);
    }
    VBPart_Move(system, pos, rot, time);
    VBPart_Constrain(system);
    system->flags ^= VBPART_SWAPPED;
    system->time = time;
}

/* What VBPart_Update() does, with the particles copied to the scratchpad (SPR) while it works. */
void VBPart_UpdateSpr(sVBParticleSystem *system, const sVec3 *pos, const sMat33 *rot, u32 time) {
    sVBParticle *particles = system->particles;
    sVec3Quad *normals = system->normals;
    f32 elapsed = (time - system->time) * SECONDS_PER_MS;
    f32 step = elapsed * elapsed;
    u32 qwc;

    if (system->time >= time) {
        system->time = time;
        return;
    }
    if (system->flags & VBPART_SWAPPED) {
        system->current = 0;
        system->previous = 1;
    } else {
        system->previous = 0;
        system->current = 1;
    }
    if (system->numParticles > VBPART_MAX_PARTICLES) {
        while (TRUE) {
            printf("\n>512 particles");
        }
    }
    SyncDCache(particles, particles + system->numParticles);
    qwc = system->numParticles * 2;
    SPR_WAIT_ANY();
    SPR_COPY_TO(0, particles, qwc);
    SPR_WAIT_TO();
    system->particles = SCRATCH->particles;
    if (system->numParticles < SCRATCH_MAX_PARTICLES - 1) {
        system->normals = SCRATCH->normals;
        SPR_COPY_TO(offsetof(sVBScratch, normals), normals, system->numParticles);
        SPR_WAIT_TO();
    }
    Particle_AccumulateForces(system);
    Vec4_Set(&g_partStepSquared, step, step, step, step);
    Vec4_Copy(&g_partGravity, (sVec4 *)&system->gravity);
    Vec4_Copy(&g_partWind, (sVec4 *)&system->wind);
    VBPart_LoadConstants();
    if (!(system->flags & VBPART_FREE)) {
        VBPart_PlaceFixed(system, pos, rot);
    }
    VBPart_Move(system, pos, rot, time);
    VBPart_Constrain(system);
    system->flags ^= VBPART_SWAPPED;
    system->time = time;
    SPR_WAIT_ANY();
    SPR_COPY_FROM(0, particles, qwc);
    InvalidDCache(particles, particles + system->numParticles);
    if (system->numParticles < SCRATCH_MAX_PARTICLES - 1) {
        SPR_WAIT_FROM();
        SPR_COPY_FROM(offsetof(sVBScratch, normals), normals, system->numParticles);
    }
    while ((*D8_CHCR & CHCR_START) || (*D9_CHCR & CHCR_START)) { }
    system->particles = particles;
    system->normals = normals;
}

/* Moves the free particles one step on, out of their two last positions. With VBPART_WIND it also works out
   every normal, and with VBPART_SWAY_X or VBPART_SWAY_Y the fixed particles sway. */
static void VBPart_Move(sVBParticleSystem *system, const sVec3 *pos, const sMat33 *rot, u32 time) {
    u32 previous = system->previous;
    u32 current = system->current;
    sVBParticle *particle = system->particles + system->numFixed;
    sVec3Quad *normal = system->normals + system->numFixed;
    u32 i;

    if (system->flags & VBPART_WIND) {
        const sVBEdges *edges;

        for (i = system->numFixed; i < system->numParticles; i++) {
            VBPart_StepInWind(&particle->pos[current], &particle->pos[previous], normal);
            particle++;
            normal++;
        }
        normal = system->normals;
        edges = system->edges;
        for (i = 0; i < system->numParticles; i++) {
            VBPart_FindNormal(normal, edges->edges[0], edges->edges[1]);
            normal++;
            edges++;
        }
    } else {
        for (i = system->numFixed; i < system->numParticles; i++) {
            VBPart_Step(&particle->pos[current], &particle->pos[previous]);
            particle++;
        }
    }
    if (system->flags & VBPART_SWAY_Y) {
        const sVec3 *fixedPos = system->fixedPos;
        u32 wave;

        particle = system->particles;
        for (wave = 0; wave < NUM_WAVES; wave++) {
            g_partWaves[wave] = Angle_Cos(time % g_partWavePeriods[wave] * 65536 / g_partWavePeriods[wave]) *
                                WAVE_HEIGHT;
        }
        for (i = 0; i < system->numFixed; i++) {
            particle->pos[0].xyz.y = fixedPos->y + g_partWaves[i % NUM_WAVES];
            particle->pos[1].xyz.y = fixedPos->y + g_partWaves[i % NUM_WAVES];
            particle++;
            fixedPos++;
        }
    }
    if (system->flags & VBPART_SWAY_X) {
        const sVec3 *fixedPos = system->fixedPos;
        f32 height = Angle_Cos(time % SWAY_X_SWELL_PERIOD * 65536 / SWAY_X_SWELL_PERIOD) * SWAY_X_WIDTH;
        u32 wave;

        particle = system->particles;
        for (wave = 0; wave < NUM_WAVES; wave++) {
            // All the same: the fixed particles go together
            g_partWaves[wave] = Angle_Cos(time % SWAY_X_PERIOD * 65536 / SWAY_X_PERIOD) * height;
        }
        for (i = 0; i < system->numFixed; i++) {
            particle->pos[0].xyz.x = fixedPos->x + g_partWaves[i % NUM_WAVES];
            particle->pos[1].xyz.x = fixedPos->x + g_partWaves[i % NUM_WAVES];
            particle++;
            fixedPos++;
        }
    }
}

/* Pulls the two ends of each spring to its length, and takes the free particles out of the shapes. A fixed
 * end stays where it is: the other one goes all the way. */
static void VBPart_Constrain(sVBParticleSystem *system) {
    u32 pass;
    u32 i;
    u32 j;
    sVBSpring *spring;
    const sVBSphere *sphere;
    const sVBPlane *plane;
    const sVBLimb *limb;
    u32 current = system->current;

    for (pass = 0; pass < system->numIterConstraint; pass++) {
        // Moved on by `current`, so that pos[0] of each is its position now
        sVBParticle *particle = (sVBParticle *)&system->particles->pos[current];
        sVBParticle *first = particle + system->numFixed;

        for (i = system->firstSpring, spring = system->springs + i; i < system->numSprings; i++, spring++) {
            VBPart_PullSpring(&particle[spring->particles[0]].pos[0], &particle[spring->particles[1]].pos[0],
                              &spring->way, spring->particles[0] - system->numFixed,
                              spring->particles[1] - system->numFixed, spring->length);
        }
        for (i = 0, sphere = system->spheres; i < system->numSpheres; i++, sphere++) {
            for (j = system->numFixed, particle = first; j < system->numParticles; j++, particle++) {
                sVec3 way;
                f32 lengthSquared;
                f32 scale;

                Vec3_Subtract(&way, &particle->pos[0].xyz, &sphere->center);
                lengthSquared = Vec3_Dot(&way, &way);
                if (lengthSquared < sphere->radiusSquared) {
                    scale = (lengthSquared - sphere->radiusSquared) / (sphere->radiusSquared + lengthSquared);
                    Vec3_ScaleBy(&way, scale);
                    Vec3_OffsetBack(&particle->pos[0].xyz, &way);
                }
            }
        }
        for (i = 0, plane = system->planes; i < system->numPlanes; i++, plane++) {
            for (j = system->numFixed, particle = first; j < system->numParticles; j++, particle++) {
                sVec3 way;
                f32 depth;

                Vec3_Subtract(&way, &particle->pos[0].xyz, &plane->pos);
                depth = Vec3_Dot(&plane->normal, &way);
                if (depth < 0.0f) {
                    Vec3_Scale(&way, &plane->normal, depth);
                    Vec3_OffsetBack(&particle->pos[0].xyz, &way);
                }
            }
        }
        for (i = 0, limb = system->limbs; i < system->numLimbs; i++, limb++) {
            sVec3 end;

            Vec3_Scale(&end, &limb->direction.xyz, limb->length);
            for (j = system->numFixed, particle = first; j < system->numParticles; j++, particle++) {
                sVec3 way;
                sVec3 along;
                sVec3 across;
                f32 lengthSquared;

                Vec3_Subtract(&way, &particle->pos[0].xyz, &limb->pos);
                Vec3_Scale(&along, &limb->direction.xyz, Vec3_Dot(&way, &limb->direction.xyz));
                Vec3_Subtract(&across, &way, &along);
                lengthSquared = Vec3_GetLengthSquared(&across);
                if (lengthSquared < limb->radiusSquared) {
                    f32 length = Vec3_GetLengthExact(&across);
                    f32 scale = limb->radius / length - 1.0f;

                    Vec3_ScaleBy(&across, scale);
                    Vec3_Offset(&particle->pos[0].xyz, &across);
                }
            }
        }
    }
}

/* Turns the offsets of a file into pointers. */
void VBPart_Link(sVBParticleSystem *system) {
    u32 i;

    if (system->flags & VBPART_LINKED) {
        return;
    }
    system->flags |= VBPART_LINKED;
    system->particles = (sVBParticle *)((u32)system + (u32)system->particles);
    system->fixedPos = (sVec3 *)((u32)system + (u32)system->fixedPos);
    system->edges = (sVBEdges *)((u32)system + (u32)system->edges);
    system->normals = (sVec3Quad *)((u32)system + (u32)system->normals);
    system->fixedBones = (u8 *)((u32)system + (u32)system->fixedBones);
    system->springs = (sVBSpring *)((u32)system + (u32)system->springs);
    if (system->spheres != NULL) {
        system->spheres = (sVBSphere *)((u32)system + (u32)system->spheres);
    }
    if (system->planes != NULL) {
        system->planes = (sVBPlane *)((u32)system + (u32)system->planes);
    }
    if (system->limbs != NULL) {
        system->limbs = (sVBLimb *)((u32)system + (u32)system->limbs);
    }
    for (i = 0; i < system->numParticles; i++) {
        sVBEdges *edges = &system->edges[i];

        edges->edges[0] = (sVec3Quad *)((u32)system + (u32)edges->edges[0]);
        edges->edges[1] = (sVec3Quad *)((u32)system + (u32)edges->edges[1]);
    }
}
