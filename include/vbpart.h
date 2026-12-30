// vbpart.h -- systems of particles held together by springs: the net, and hair and cloth of the characters
//
// The prefix is from the allocation tags ("VB Particle Systems", " VB Particles", " VB Particle normals").

#ifndef VBPART_H
#define VBPART_H

#include "common.h"
#include "mat.h"

#define VBPART_MAX_PARTICLES    512

typedef struct {
    sVec3Quad pos[2];                       // now and before: see sVBParticleSystem.current
} sVBParticle;

// Keeps two particles at a distance. Invented name, as the next ones.
typedef struct {
    sVec3Quad way;                          // from the first to the second, before they were moved
    u32       particles[2];
    f32       length;
    u8        unk1C[20];
} sVBSpring;

// The particles stay out of it
typedef struct {
    sVec3 center;
    u8    unkC[4];
    f32   radius;
    f32   radiusSquared;
    u8    unk18[8];
} sVBSphere;

typedef struct {
    sVec3 pos;
    sVec3 normal;
} sVBPlane;

// Two springs of a particle, or rather their `way`: the normal is at right angles to both
typedef struct {
    sVec3Quad *edges[2];
} sVBEdges;

// sVBParticleSystem.flags
#define VBPART_LINKED       0x001           // the offsets of the file are pointers now
#define VBPART_SWAPPED      0x002           // `current` is 0 in the next update
#define VBPART_WIND         0x004
#define VBPART_ALLOCATED    0x008           // not from a file
#define VBPART_FREE         0x010           // the fixed particles are not placed
#define VBPART_SWAY_Y       0x040           // the fixed ones go up and down
#define VBPART_SWAY_X       0x080           // or to the sides
#define VBPART_BONES        0x200           // each fixed particle follows a bone of its own

// sVBCollider.kind: the shape that is at `target`. Any other number is a limb: a point, a direction and a
// length (invented names, after the sSphereConstraint and sPlaneConstraint of the prototype)
enum {
    COLLIDER_SPHERE,                        // its center: the radius does not change
    COLLIDER_PLANE                          // a point, and its normal
};

// What the particles of a character go round. Its bone carries it. Invented name.
typedef struct {
    int   kind;                             // COLLIDER_...
    int   bone;
    sVec3 pos;                              // these two in the space of the bone
    sVec3 end;
    f32   radius;                           // nothing reads it (prototype name)
    u32   target;                           // where the result goes: an offset from the start of the system
} sVBCollider;

// The result of a collider that has a point, a direction and a length. It works as a cylinder without ends.
// Invented name.
typedef struct {
    sVec3     pos;
    u8        unkC[4];
    sVec3Quad direction;                    // of length 1
    f32       radius;
    f32       radiusSquared;
    f32       length;
    u8        unk2C[4];
} sVBLimb;

typedef struct {
    sVec3Quad    wind;
    sVec3Quad    gravity;
    u32          flags;                     // VBPART_...
    u32          time;                      // of the last update
    u32          previous;                  // these two: indices in sVBParticle.pos
    u32          current;
    u32          numParticles;
    u32          numFixed;                  // the first ones, which the bones carry
    u8           unk38[4];
    sVBParticle *particles;
    sVec3       *fixedPos;                  // in the space of their bones
    sVBEdges    *edges;                     // of each particle, for its normal
    sVec3Quad   *normals;                   // one for each particle, then a second set: see VBPart_Draw()
    u8          *fixedBones;
    u32          numSprings;
    u32          firstSpring;               // the ones before it are not worked out
    u32          numSpheres;
    u32          numLimbs;
    u32          numPlanes;
    u32          numIterConstraint;         // how many times the springs and the shapes are worked out
                                            // (prototype name)
    sVBSpring   *springs;
    sVBSphere   *spheres;
    sVBLimb     *limbs;
    sVBPlane    *planes;
    sVBCollider  colliders[0];              // in a file: up to the particles
} sVBParticleSystem;

// A pool of systems. Only VBPart_Init() uses it, and nothing calls that
typedef struct {
    sVBParticleSystem *systems;
    u32                maxSystems;
    u32                aParticleWeights[64];       // (prototype name)
} sVBParticlePool;

// vbpart.c
void VBPart_Update(sVBParticleSystem *system, const sVec3 *pos, const sMat33 *rot, u32 time);
void VBPart_UpdateSpr(sVBParticleSystem *system, const sVec3 *pos, const sMat33 *rot, u32 time);
void VBPart_Link(sVBParticleSystem *system);                    // turns the offsets into pointers

// vbsystem.c
void Particle_AccumulateForces(sVBParticleSystem *system);
void VBPart_PlaceFixed(sVBParticleSystem *system, const sVec3 *pos, const sMat33 *rot);
void VBPart_SetTime(sVBParticleSystem *system, u32 time);       // without moving the particles
void VBPart_Draw(const sVBParticleSystem *system);

#endif
