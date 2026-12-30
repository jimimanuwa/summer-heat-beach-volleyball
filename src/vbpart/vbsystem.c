// vbsystem.c -- systems of particles held together by springs: making them, carrying their fixed particles,
// and drawing them. vbpart.c moves the rest.
//
// The prefix is from the allocation tags. Function names are invented unless noted.

#include "common.h"
#include "libc.h"
#include "mat.h"
#include "mem.h"
#include "prim.h"
#include "vbpart.h"
#include "vec.h"

#define MAX_SYSTEMS             64
#define NORMAL_LENGTH           0.1f                // in the drawing for debugging

// The colors of the drawing for debugging
#define COLOR_SPRING            Color_Pack(255, 0, 255, 0)
#define COLOR_FIXED             Color_Pack(255, 255, 0, 0)
#define COLOR_FREE              Color_Pack(255, 0, 0, 0)
#define COLOR_NORMAL            Color_Pack(255, 0, 0, 255)
#define COLOR_QUAD              Color_Pack(255, 255, 143, 47)

sVBParticlePool g_particlePool;

/* Allocates a pool of systems, which nothing takes one from: VBPart_Create() receives its system. Nothing
   calls it, nor VBPart_Create() and VBPart_Destroy(). */
void VBPart_Init(void) {
    u32 i;
    sVBParticleSystem *system;

    g_particlePool.maxSystems = MAX_SYSTEMS;
    g_particlePool.systems = Mem_Malloc(MAX_SYSTEMS * sizeof(sVBParticleSystem), "VB Particle Systems");
    for (i = 0; i < g_particlePool.maxSystems; i++) {
        system = &g_particlePool.systems[i];
        memset(system, 0, sizeof(*system));
        system->numIterConstraint = 1;
    }
}

/* Does nothing. (prototype name) */
void Particle_AccumulateForces(sVBParticleSystem *system) {
}

/* Carries the fixed particles: all with the same place, or each with that of its bone. */
void VBPart_PlaceFixed(sVBParticleSystem *system, const sVec3 *pos, const sMat33 *rot) {
    u32 i;
    sVBParticle *particle;
    u8 bone;
    u32 current = system->current;

    if (system->flags & VBPART_BONES) {
        particle = system->particles;
        for (i = 0; i < system->numFixed; i++) {
            bone = system->fixedBones[i];
            Vec3_MulMat(&particle->pos[current].xyz, &system->fixedPos[i], &rot[bone]);
            Vec3_Offset(&particle->pos[current].xyz, &pos[bone]);
            particle++;
        }
    } else {
        particle = system->particles;
        for (i = 0; i < system->numFixed; i++) {
            Vec3_MulMat(&particle->pos[current].xyz, &system->fixedPos[i], rot);
            Vec3_Offset(&particle->pos[current].xyz, pos);
            particle++;
        }
    }
}

void VBPart_SetTime(sVBParticleSystem *system, u32 time) {
    system->time = time;
}

/* Allocates the arrays of a system that is not from a file, all zeros. There are none for the edges, the
   bones and places of the fixed particles, and the limbs. Nothing calls it. */
void VBPart_Create(sVBParticleSystem *system, u32 numParticles, u32 numSprings, u32 numSpheres,
                   u32 numPlanes) {
    system->numParticles = numParticles;
    system->numSprings = numSprings;
    system->numSpheres = numSpheres;
    system->numPlanes = numPlanes;
    system->normals = Mem_Malloc(2 * numParticles * sizeof(sVec3Quad), " VB Particle normals");
    system->particles = Mem_Malloc(system->numParticles * sizeof(sVBParticle), " VB Particles");
    system->springs = Mem_Malloc(system->numSprings * sizeof(sVBSpring), " VB Particle Springs Cons");
    system->spheres = Mem_Malloc(system->numSpheres * sizeof(sVBSphere), " VB Particle Sphere Cons");
    system->planes = Mem_Malloc(system->numPlanes * sizeof(sVBPlane), " VB Particle Plane Cons");
    memset(system->normals, 0, 2 * system->numParticles * sizeof(sVec3Quad));
    memset(system->particles, 0, system->numParticles * sizeof(sVBParticle));
    memset(system->springs, 0, system->numSprings * sizeof(sVBSpring));
    memset(system->spheres, 0, system->numSpheres * sizeof(sVBSphere));
    memset(system->planes, 0, system->numPlanes * sizeof(sVBPlane));
    system->flags |= VBPART_ALLOCATED;
}

/* Frees what VBPart_Create() has allocated, and does nothing to a system from a file. The flag and the
   pointers stay, so a second call would free them again. Nothing calls it. */
void VBPart_Destroy(sVBParticleSystem *system) {
    if (system->flags & VBPART_ALLOCATED) {
        Mem_Free(system->normals);
        Mem_Free(system->particles);
        Mem_Free(system->springs);
        Mem_Free(system->spheres);
        Mem_Free(system->planes);
    }
}

/* Does nothing. Nothing calls it. (prototype name) */
void Particle_RenderSprings(sVBParticleSystem *system) {
}

/* Draws the springs, two normals of each particle, and the spheres. `point` and `quad` are filled in, but
   never drawn. */
void VBPart_Draw(const sVBParticleSystem *system) {
    u32 i;
    u32 j;
    u32 current = system->current;
    const sVBSpring *spring;
    const sVBSphere *sphere;
    sPrimLine line = gPrimBufLineIdentity;
    sPrimPoint point = gPrimBufPointIdentity;
    sPrimQuad quad = gPrimBufQuadIdentity;

    line.vertices[0].color = COLOR_SPRING;
    line.vertices[1].color = COLOR_SPRING;
    point.color = COLOR_FIXED;
    quad.vertices[0].color = COLOR_QUAD;
    quad.vertices[1].color = COLOR_QUAD;
    quad.vertices[2].color = COLOR_QUAD;
    quad.vertices[3].color = COLOR_QUAD;
    spring = system->springs;
    for (i = 0; i < system->numSprings; i++, spring++) {
        const sVec3Quad *start = &system->particles[spring->particles[0]].pos[current];
        const sVec3Quad *end = &system->particles[spring->particles[1]].pos[current];

        line.vertices[0].pos.x = start->xyz.x;
        line.vertices[0].pos.y = start->xyz.y;
        line.vertices[0].pos.z = start->xyz.z;
        line.vertices[1].pos.x = end->xyz.x;
        line.vertices[1].pos.y = end->xyz.y;
        line.vertices[1].pos.z = end->xyz.z;
        Prim_AddLine(&line);
    }
    for (j = 0; j < system->numParticles; j++) {
        const sVec3Quad *pos = &system->particles[j].pos[current];

        point.pos.x = pos->xyz.x;
        point.pos.y = pos->xyz.y;
        point.pos.z = pos->xyz.z;
        if (j < system->numFixed) {
            point.color = COLOR_FIXED;
        } else {
            point.color = COLOR_FREE;
        }
        // Its two normals, as lines that start at the particle
        {
            sVec3 way;

            Vec3_Copy(&way, &system->normals[j].xyz);
            Vec3_ScaleBy(&way, NORMAL_LENGTH);
            if (j < system->numFixed) {
                line.vertices[0].color = COLOR_FIXED;
                line.vertices[1].color = COLOR_FIXED;
            } else {
                line.vertices[0].color = COLOR_NORMAL;
                line.vertices[1].color = COLOR_NORMAL;
            }
            line.vertices[0].pos.x = point.pos.x;
            line.vertices[0].pos.y = point.pos.y;
            line.vertices[0].pos.z = point.pos.z;
            line.vertices[1].pos.x = point.pos.x + way.x;
            line.vertices[1].pos.y = point.pos.y + way.y;
            line.vertices[1].pos.z = point.pos.z + way.z;
            Prim_AddLine(&line);
            Vec3_Copy(&way, &system->normals[system->numParticles + j].xyz);
            Vec3_ScaleBy(&way, NORMAL_LENGTH);
            line.vertices[0].color = COLOR_FIXED;
            line.vertices[1].color = COLOR_FIXED;
            line.vertices[0].pos.x = point.pos.x;
            line.vertices[0].pos.y = point.pos.y;
            line.vertices[0].pos.z = point.pos.z;
            line.vertices[1].pos.x = point.pos.x + way.x;
            line.vertices[1].pos.y = point.pos.y + way.y;
            line.vertices[1].pos.z = point.pos.z + way.z;
            Prim_AddLine(&line);
        }
    }
    sphere = system->spheres;
    for (j = 0; j < system->numSpheres; j++) {
        Prim_AddSphere(&sphere->center, sphere->radius, COLOR_FIXED);
        sphere++;
    }
}
