// sand.c -- the sand of the beach: a grid of vertices that the feet and the balls push down
//
// Names are invented unless noted, but for the two allocation tags.
//
// Three grids were planned, each with squares twice as large as those of the one inside it. Only the finest
// is made: nothing calls what would add the others. A vertex has a level, which gives its height, and a small
// shift. Its color depends on the levels of its neighbours, which is why those are lit again with it.

#include "common.h"
#include "court.h"
#include "game.h"
#include "libc.h"
#include "light.h"
#include "mat.h"
#include "mem.h"
#include "picture.h"
#include "prim.h"
#include "random.h"
#include "rdr.h"
#include "res.h"
#include "sand.h"
#include "shape.h"
#include "texture.h"
#include "vec.h"

#define SAND_NEIGHBOURS     6
#define SAND_MAX_COPIES     6                   // of a vertex, in the strips

#define SAND_MAX_CHANGED    128                 // vertices that are lit again in a frame

// In sSandVertex.flags
#define SAND_KIND_MASK      0x1f                // index in g_sandKindList and s_numNeighbours
#define SAND_CHANGED        0x20                // it is in sSand.changed

#define SAND_HEIGHT         0.100000784f
#define SAND_REST_LEVEL     30                  // of a vertex that nobody has touched
#define SAND_LEVEL_HEIGHT   0.00333335949f      // of one level, in metres
#define SAND_SHIFT_SIZE     0.000703125028f     // of one step of sSandVertex.shiftX and shiftZ, in metres
#define SAND_MAX_SLOPE      10                  // between two neighbours, in levels
#define SAND_LOW_LEVEL      10                  // what Sand_MakeLow() goes to

#define STRIP_COLOR         0x7f7f7f7f
#define TEXTURE_PER_METRE   0.125f

#define MAX_BATCH           312                 // quadwords of VU1 memory that a part can fill
#define MAX_PART_SIZE       304
#define NUM_COLUMNS         3                   // the strips are cut in three
#define STRIP_SIZE(n)       ((n) * 3 + 1)       // quadwords of a strip of so many vertices

typedef struct {
    u8  flags;                                  // SAND_...
    s8  shiftX;                                 // how far it was pushed, in SAND_SHIFT_SIZE
    s8  level;                                  // the height
    s8  shiftZ;
    u32 numCopies;
    u16 neighbours[SAND_NEIGHBOURS];            // indices in sSand.vertices
    u16 positions[SAND_MAX_COPIES];             // where the copies are in the shape
    u16 colors[SAND_MAX_COPIES];
} sSandVertex;

// Where a vertex is. FINE_...: on an edge of the finest grid, where the middle one begins; MIDDLE_...: the
// same for the two others. HALFWAY: it is in the middle of a side of one of the larger squares
enum {
    SAND_KIND_FINE,
    SAND_KIND_MIDDLE,
    SAND_KIND_COARSE,
    SAND_KIND_FINE_LOW_X_HIGH_Z,
    SAND_KIND_FINE_HIGH_X_HIGH_Z,
    SAND_KIND_FINE_LOW_X_LOW_Z,
    SAND_KIND_FINE_HIGH_X_LOW_Z,
    SAND_KIND_MIDDLE_LOW_X_HIGH_Z,
    SAND_KIND_MIDDLE_HIGH_X_HIGH_Z,
    SAND_KIND_MIDDLE_LOW_X_LOW_Z,
    SAND_KIND_MIDDLE_HIGH_X_LOW_Z,
    SAND_KIND_FINE_HALFWAY_HIGH_Z,
    SAND_KIND_FINE_HALFWAY_LOW_Z,
    SAND_KIND_FINE_HALFWAY_LOW_X,
    SAND_KIND_FINE_HALFWAY_HIGH_X,
    SAND_KIND_MIDDLE_HALFWAY_HIGH_Z,
    SAND_KIND_MIDDLE_HALFWAY_LOW_Z,
    SAND_KIND_MIDDLE_HALFWAY_LOW_X,
    SAND_KIND_MIDDLE_HALFWAY_HIGH_X,
    SAND_KIND_FINE_HIGH_Z,
    SAND_KIND_FINE_LOW_Z,
    SAND_KIND_FINE_LOW_X,
    SAND_KIND_FINE_HIGH_X,
    SAND_KIND_MIDDLE_HIGH_Z,
    SAND_KIND_MIDDLE_LOW_Z,
    SAND_KIND_MIDDLE_LOW_X,
    SAND_KIND_MIDDLE_HIGH_X,
    NUM_SAND_KINDS
};

// How the neighbours of a vertex are placed
typedef struct {
    f32   slopes[8];                            // 1 over the distance to each
    sVec3 edges[8];                             // the directions, of length 1. y is always 0
} sSandKind;

// The vertices of each grid that are in a rectangle
typedef struct {
    int firstX[3];
    int firstZ[3];
    int lastX[3];
    int lastZ[3];
    int flags;                              // (prototype name)
} sSandArea;

// The squares of a grid go from outer0 to outer1, but for those from inner0 to inner1: a finer grid is there
typedef struct {
    int outer0;
    int inner0;
    int inner1;
    int outer1;
} sSandRing;

typedef struct {
    int x0;
    int x1;
    int z0;
    int z1;
} sSandRange;

typedef struct {
    f32 x0;
    f32 x1;
    f32 z0;
    f32 z1;
} sSandBounds;

typedef struct {
    u16          numVertices;
    u16          numIdx;                        // (prototype name)
    u32          sizeDL;                        // (prototype name)
    u16          numStrip;                      // (prototype name)
    u16          numTri;                        // (prototype name)
    sShape       shape;
    sSandVertex *vertices;                      // of the finest grid
    f32          cells[3];                      // the size of a square of each of the three grids, in metres
    f32          cellsPerMetreX[3];             // never read: cellsPerMetreZ, which is equal, serves x too
    f32          cellsPerMetreZ[3];             // 1 / cells
    int          halfSizes[3][2];               // in squares, along x and z
    int          limitsX[3];                    // what can be moved is nearer to the middle than this
    int          limitsZ[3];
    sSandBounds  bounds[2];                     // of the two finest grids, in metres
    u16         *grids[2];                      // of the two others: indices in `vertices`
    sSandRange   range;                         // of the squares of the finest grid
    sSandRing    rings[2][2];                   // of the two others, along x and z
    u16          numVtxCell0;                   // (prototype name)
    u16          numVtxCell01;                  // (prototype name)
    u16          gridWidths[2];                 // of the two others
    u32          numChanged;
    u32          maxChanged;                    // the most there have been
    u16          changed[SAND_MAX_CHANGED];     // indices in `vertices`
    sRdrTexture *texture;
    sRdrTexture *pTexDetail;                    // (prototype name)
    sRdrTexture *pTexGloss;                     // (prototype name)
    sRdrTexture *pTexSandP;                     // (prototype name)
} sSand;

void Sand_WorkOutGrids(void);
void Sand_Allocate(void);
void Sand_AddVertex(sSandVertex *vertex, f32 x, f32 y, f32 z, f32 u, f32 v, u32 color);
void Sand_BuildMesh(void);
static void Sand_LinkNeighbours(void);
static u16  Sand_GetIndex(int x, int z);
static u16  Sand_GetIndex2(int x, int z);
static u16  Sand_GetIndex3(int x, int z);
static void Sand_Reset(void);
static void Sand_LightVertex(u16 index);

void VB_Sand_SetLockedVtx(void);
void Sand_WorkOutKinds(void);

// The side of a square of the middle grid and of the finest one, in metres
static f32 gCell1s;
static f32 gCell0s;

static u16 s_numNeighbours[NUM_SAND_KINDS] = {
    6, 6, 6, 6, 4, 4, 6, 6, 4, 4, 6, 6, 6, 6, 6, 6, 6, 6, 6, 5, 5, 5, 5, 5, 5, 5, 5
};
sVec3 g_sandAmbientColor = { 64.0f, 64.0f, 64.0f };        // of the sand without the sun
sSand g_sand = { 0 };
// Two registers of Sand_WorkOutKinds() depend on the letters of this name: GCSE sorts the symbols by them
sSandKind g_sandKindList[NUM_SAND_KINDS] = { 0 };
sSandArea g_sandArea = { 0 };

static u32 s_squareColor = 0x80808080;
u8  g_sandColor[4] = { 128, 128, 128, 127 };            // red first. Nothing reads it
static f32 s_halfLength = 14.5f;                        // of the sand, in metres, along x
static f32 s_halfWidth = 10.0f;
static f32 s_lineX = 8.0f;                              // where the lines of the court are
static f32 s_lineZ = 4.0f;
static f32 s_cell = 0.61f;                              // the side of a square of the coarsest grid
static f32 s_middleLength = 0.82f;                      // how much of the sand the grids cover
static f32 s_middleWidth = 0.8f;
static f32 s_fineLength = 0.552f;
static f32 s_fineWidth = 0.4f;
u32 g_sandMaxCopies = 0;                                // of any vertex
static f32 s_pressDepth = 12 * SAND_LEVEL_HEIGHT;       // also how high the rim goes
static f32 s_maxShift = 4 * SAND_SHIFT_SIZE;
static f32 s_innerPart = 0.6f;                          // of the area that goes down whole
static f32 s_outerPart = 1.0f;                          // of the area that moves
static int s_maxLevels = 12;                            // that Sand_MakeLow() moves a vertex at once

/* Makes the sand, with a plain texture. */
static void Sand_Init(void) {
    Mem_SetHeap(gMemMainHeap);
    g_sand.texture = gpWhiteTexture;
    g_sand.pTexDetail = NULL;
    g_sand.pTexGloss = NULL;
    g_sand.pTexSandP = NULL;
    Rdr_TexConstruct(g_sand.texture, 0);
    Sand_BuildMesh();
    Sand_WorkOutKinds();
    Sand_Reset();
    VB_Sand_SetLockedVtx();
    g_sand.maxChanged = 0;
}

/* Makes the sand, and loads its texture. */
void Sand_Load(void) {
    Sand_Init();
    g_sand.texture = Res_Load("sand01.tex", NULL, 0, 0, "sand01.tex");
    g_sand.pTexDetail = NULL;
    g_sand.pTexGloss = NULL;
    g_sand.pTexSandP = NULL;
    g_sand.shape.textures[0] = g_sand.texture;
    g_sand.shape.textureSize = g_sand.shape.textures[0]->size;
    Rdr_TexConstruct(g_sand.texture, 0);
    Sand_Reset();
    VB_Sand_SetLockedVtx();
    g_sand.maxChanged = 0;
}

/* Makes flat sand have the color of the first vertex of a model: the ambient color gets what the first light
   does not give. The lights have to be set before, and it shows only when the vertices are lit again. */
void Sand_SetColor(const sShape *shape) {
    const u8 *color = (const u8 *)shape->colors;
    u8 red = color[0];
    u8 green = color[1];
    u8 blue = color[2];
    f32 slope = g_rdr.lights->directions[0].y;

    g_sandColor[0] = red;
    g_sandColor[1] = green;
    g_sandColor[2] = blue;
    g_sandColor[3] = 127;
    g_sandAmbientColor.x = red - slope * g_rdr.lights->colors[0].x;
    g_sandAmbientColor.y = green - slope * g_rdr.lights->colors[0].y;
    g_sandAmbientColor.z = blue - slope * g_rdr.lights->colors[0].z;
}

void Sand_ClearChanged(void) {
    g_sand.numChanged = 0;
}

/* Lights again the vertices that were moved. */
void Sand_LightChanged(void) {
    u32 i;

    for (i = 0; i < g_sand.numChanged; i++) {
        Sand_LightVertex(g_sand.changed[i]);
        g_sand.vertices[g_sand.changed[i]].flags &= ~SAND_CHANGED;
    }
}

/* Does nothing in the retail game. (prototype name) */
void VB_Sand_SetLockedVtx(void) {
}

// The first five are what Sand_Allocate() made room for, and nothing reads them. Nothing reads gStripACW nor
// g_lastVertices either
u32 gNumStrip;
u32 gNumPrim;
u32 gNumVert;
u32 gNumTri;
u32 gNumRGB;
u32 g_partSize;                                 // of the part that is being filled, in quadwords
u32 gStripACW;
sSandVertex *g_lastVertices[2];
int g_lastIndex;

#define NUM_RIPPLES 128

typedef struct {
    f32 x;
    f32 z;
    f32 height;
    f32 radius;
} sSandRipple;

/* Works out the sizes of the three grids. */
void Sand_WorkOutGrids(void) {
    g_sand.numVertices = 0;
    g_sand.numIdx = 0;
    gCell1s = s_cell * 0.5f;
    gCell0s = gCell1s * 0.5f;
    g_sand.cells[2] = s_cell;
    g_sand.cells[1] = gCell1s;
    g_sand.cells[0] = gCell0s;
    g_sand.cellsPerMetreX[0] = 1.0f / gCell0s;
    g_sand.cellsPerMetreX[1] = 1.0f / gCell1s;
    g_sand.cellsPerMetreX[2] = 1.0f / s_cell;
    g_sand.cellsPerMetreZ[0] = 1.0f / gCell0s;
    g_sand.cellsPerMetreZ[1] = 1.0f / gCell1s;
    g_sand.cellsPerMetreZ[2] = 1.0f / s_cell;
    g_sand.halfSizes[2][0] = s_halfLength / s_cell;
    g_sand.halfSizes[2][1] = s_halfWidth / s_cell;
    g_sand.halfSizes[1][0] = s_halfLength * s_middleLength / gCell1s;
    g_sand.halfSizes[1][1] = s_halfWidth * s_middleWidth / gCell1s;
    g_sand.halfSizes[0][0] = s_halfLength * s_fineLength / gCell0s;
    g_sand.halfSizes[0][1] = s_halfWidth * s_fineWidth / gCell0s;
    g_sand.limitsX[0] = g_sand.halfSizes[0][0];
    g_sand.limitsX[1] = g_sand.halfSizes[1][0];
    g_sand.limitsX[2] = g_sand.halfSizes[2][0] - 1;
    g_sand.limitsZ[0] = g_sand.halfSizes[0][1];
    g_sand.limitsZ[1] = g_sand.halfSizes[1][1];
    g_sand.limitsZ[2] = g_sand.halfSizes[2][1] - 1;
    // BUG: z1 gets the end in x. Nothing reads `bounds`
    g_sand.bounds[0].x0 = -g_sand.halfSizes[0][0] * gCell0s;
    g_sand.bounds[0].x1 = (g_sand.halfSizes[0][0] + 1) * gCell0s;
    g_sand.bounds[0].z0 = -g_sand.halfSizes[0][1] * gCell0s;
    g_sand.bounds[0].z1 = (g_sand.halfSizes[0][0] + 1) * gCell0s;
    g_sand.bounds[1].x0 = -g_sand.halfSizes[1][0] * gCell1s;
    g_sand.bounds[1].x1 = (g_sand.halfSizes[1][0] + 1) * gCell1s;
    g_sand.bounds[1].z0 = -g_sand.halfSizes[1][1] * gCell1s;
    g_sand.bounds[1].z1 = (g_sand.halfSizes[1][0] + 1) * gCell1s;
    g_sand.gridWidths[0] = g_sand.halfSizes[1][1] * 2 + 1;
    g_sand.gridWidths[1] = g_sand.halfSizes[2][1] * 2 + 1;
    g_sand.range.x0 = -g_sand.halfSizes[0][0];
    g_sand.range.x1 = g_sand.halfSizes[0][0];
    g_sand.range.z0 = -g_sand.halfSizes[0][1];
    g_sand.range.z1 = g_sand.halfSizes[0][1];
    g_sand.rings[0][0].outer0 = -g_sand.halfSizes[1][0];
    g_sand.rings[0][0].inner0 = -g_sand.halfSizes[0][0] / 2;
    g_sand.rings[0][0].inner1 = g_sand.halfSizes[0][0] / 2;
    g_sand.rings[0][0].outer1 = g_sand.halfSizes[1][0];
    g_sand.rings[0][1].outer0 = -g_sand.halfSizes[1][1];
    g_sand.rings[0][1].inner0 = -g_sand.halfSizes[0][1] / 2;
    g_sand.rings[0][1].inner1 = g_sand.halfSizes[0][1] / 2;
    g_sand.rings[0][1].outer1 = g_sand.halfSizes[1][1];
    g_sand.rings[1][0].outer0 = -g_sand.halfSizes[2][0];
    g_sand.rings[1][0].inner0 = -g_sand.halfSizes[1][0] / 2;
    g_sand.rings[1][0].inner1 = g_sand.halfSizes[1][0] / 2;
    g_sand.rings[1][0].outer1 = g_sand.halfSizes[2][0];
    g_sand.rings[1][1].outer0 = -g_sand.halfSizes[2][1];
    g_sand.rings[1][1].inner0 = -g_sand.halfSizes[1][1] / 2;
    g_sand.rings[1][1].inner1 = g_sand.halfSizes[1][1] / 2;
    g_sand.rings[1][1].outer1 = g_sand.halfSizes[2][1];
}

/* Works out how so many strips of `stripLength` vertices fit in parts of MAX_BATCH quadwords. A strip that is
   too long for one is cut, and each cut repeats two vertices. Returns the number of vertices; `numStrips`
   comes back with that of the pieces. */
static u32 Sand_CountParts(u32 *numParts, u32 stripLength, u32 *numStrips) {
    u32 size = STRIP_SIZE(stripLength);
    u32 stripsPerPart;
    u32 partsPerStrip;
    u32 numVertices;

    if (size > MAX_BATCH) {
        stripsPerPart = 1;
        partsPerStrip = size / MAX_BATCH;
        if (size % MAX_BATCH) {
            partsPerStrip++;
        }
        numVertices = *numStrips * (stripLength + (partsPerStrip - 1) * 2);
    } else {
        partsPerStrip = 1;
        stripsPerPart = MAX_BATCH / size;
        numVertices = *numStrips * stripLength;
    }
    *numParts = *numStrips / stripsPerPart * partsPerStrip;
    if (*numStrips % stripsPerPart) {
        *numStrips = *numStrips % stripsPerPart;
        *numStrips = stripsPerPart * *numParts + *numStrips;
        (*numParts)++;
    } else {
        *numStrips = stripsPerPart * *numParts;
    }
    return numVertices;
}

/* Allocates the vertices of the finest grid, and the model of the sand with room for their copies. */
void Sand_Allocate(void) {
    int halfX, halfZ;
    int x0, x1, x2;
    int stripLength;
    u32 numStrips, numParts;
    u32 totalStrips = 0;
    u32 totalParts = 0;
    u32 totalVertices = 0;
    u32 totalTriangles = 0;
    u32 totalColors;
    u32 numGridVertices;
    sShape *shape;

    halfX = g_sand.halfSizes[0][0];
    halfZ = g_sand.halfSizes[0][1];
    numGridVertices = (halfX * 2 + 1) * (halfZ * 2 + 1);

    x0 = g_sand.range.x0;
    x1 = x0 + (g_sand.range.x1 - x0) / NUM_COLUMNS;
    x2 = x1 + (g_sand.range.x1 - x0) / NUM_COLUMNS;
    stripLength = (g_sand.range.x1 - x2 + 1) * 2;       // of the last column, which is the widest
    numStrips = halfZ * 2 * NUM_COLUMNS;
    totalTriangles += (stripLength - 2) * numStrips;
    totalVertices += Sand_CountParts(&numParts, stripLength, &numStrips);
    totalParts += numParts;
    totalStrips += numStrips;

    totalParts += 5;
    totalColors = totalVertices + totalParts * 3;
    totalColors = ALIGN_COLORS(totalColors);
    shape = &g_sand.shape;
    memset(shape, 0, sizeof(*shape));
    shape->flags = SHAPE_FLAG_READY | 0x20;    // nothing reads the second one
    gNumStrip = totalStrips;
    gNumPrim = totalParts;
    gNumVert = totalVertices;
    gNumTri = totalTriangles;
    gNumRGB = totalColors;
    shape->numStrips = totalStrips;
    shape->numParts = totalParts;
    shape->numParts1 = totalParts;
    shape->numTriangles = totalTriangles;
    shape->numTextures = 1;
    shape->textures = Mem_Malloc(sizeof(*shape->textures), "VB sand shape");
    shape->textures[0] = g_sand.texture;
    shape->textureSize = shape->textures[0]->size;
    shape->numVertices = totalVertices;
    shape->strips = Mem_Malloc(shape->numStrips * sizeof(*shape->strips), "VB sand shape");
    shape->parts = Mem_Malloc(shape->numParts * sizeof(*shape->parts), "VB sand shape");
    shape->radius = Float_Sqrt(Float_Square(s_halfLength) + Float_Square(s_halfWidth));
    shape->texCoords = Mem_Malloc(totalVertices * sizeof(*shape->texCoords), "VB sand shape");
    shape->positions = Mem_Malloc(totalVertices * sizeof(*shape->positions), "VB sand shape");
    shape->colors = Mem_Malloc(totalColors * sizeof(*shape->colors), "VB sand shape");
    g_sand.vertices = Mem_Malloc(numGridVertices * sizeof(sSandVertex), "VB Sand def data");
    memset(g_sand.vertices, 0, numGridVertices * sizeof(sSandVertex));
    // They count up to these sizes while the mesh is built
    shape->numParts = 0;
    shape->numVertices = 0;
    shape->numStrips = 0;
    shape->numTriangles = 0;
    shape->numColors = 0;
    shape->numTexGens = 0;
    shape->pADC = NULL;
}

/* Starts an empty part of the model of the sand, for the strips that come next. Its colors begin at a
   multiple of four, so some may be skipped. */
static void Sand_BeginPart(void) {
    sShape *shape = &g_sand.shape;
    sShapePart *part = &shape->parts[shape->numParts];

    shape->numParts++;
    shape->numColors = ALIGN_COLORS(shape->numColors);
    part->textureIndex = 0;
    part->firstStrip = shape->numStrips;
    part->firstVertex = shape->numVertices;
    part->firstColor = shape->numColors;
    part->numStrips = 0;
    part->numVertices = 0;
    part->texGen = NULL;
    part->firstTexCoord = 0;
    part->gsState = GS_STATE_OPAQUE;
    g_partSize = 0;
    g_lastIndex = 0;
}

/* Starts a strip of so many vertices, in another part if it does not fit. */
static void Sand_BeginStrip(u32 numVertices) {
    sShape *shape = &g_sand.shape;
    sShapePart *part;
    int *strip;

    if (g_partSize + STRIP_SIZE(numVertices) >= MAX_PART_SIZE) {
        Sand_BeginPart();
    }
    part = &shape->parts[shape->numParts - 1];
    strip = shape->strips[shape->numStrips];
    strip[3] = 0;
    shape->numStrips++;
    part->numStrips++;
    g_partSize++;
    gStripACW = 0;
    g_lastIndex = 0;
}

/* Adds a copy of a vertex to the strip, at SAND_HEIGHT: `y` is not used. Those that are near a line of the
   court are put on it. */
void Sand_AddVertex(sSandVertex *vertex, f32 x, f32 y, f32 z, f32 u, f32 v, u32 color) {
    sShape *shape = &g_sand.shape;
    sShapePart *part;
    sVec3Quad *position;
    sVec4 *texCoord;
    u32 *colors;
    int *strip;

    g_lastVertices[g_lastIndex] = vertex;
    g_lastIndex ^= 1;
    part = &shape->parts[shape->numParts - 1];
    g_partSize += 3;
    strip = shape->strips[shape->numStrips - 1];
    position = &shape->positions[shape->numVertices];
    texCoord = &shape->texCoords[shape->numVertices];
    colors = &shape->colors[shape->numColors];
    shape->numVertices++;
    shape->numColors++;
    part->numVertices++;
    strip[3]++;
    // BUG: the third vertex makes a triangle too. Nothing reads this count
    if ((u32)strip[3] >= 4) {
        shape->numTriangles++;
    }
    Vec3_Set(&position->xyz, x, SAND_HEIGHT, z);
    if (x < 0.0f && Float_Abs(-x - s_lineX) < gCell0s * 0.9f) {
        position->xyz.x = -s_lineX;
    } else if (Float_Abs(x - s_lineX) < gCell0s * 0.9f) {
        position->xyz.x = s_lineX;
    }
    if (z < 0.0f && Float_Abs(-z - s_lineZ) < gCell0s * 0.9f) {
        position->xyz.z = -s_lineZ;
    } else if (Float_Abs(z - s_lineZ) < gCell0s * 0.9f) {
        position->xyz.z = s_lineZ;
    }
    texCoord->x = u;
    texCoord->y = v;
    texCoord->z = 0.0f;
    texCoord->w = 1.0f;
    position->w = 0.0f;
    *colors = color;
    vertex->positions[vertex->numCopies] = shape->numVertices - 1;
    vertex->colors[vertex->numCopies] = shape->numColors - 1;
    vertex->numCopies++;
}

/* Adds the strips of a column, from `first` to `last` along x. Uses the x and z of Sand_BuildMesh(), where
   the original has these lines three times. */
#define ADD_COLUMN(first, last) \
    for (z = g_sand.range.z0; z < g_sand.range.z1; z++) { \
        Sand_BeginStrip(((last) - (first) + 1) * 2); \
        for (x = (first); x <= (last); x++) { \
            Sand_AddVertex(&g_sand.vertices[Sand_GetIndex(x, z)], x * gCell0s, 0.0f, z * gCell0s, \
                           x * -TEXTURE_PER_METRE * gCell0s, z * TEXTURE_PER_METRE * gCell0s, \
                           STRIP_COLOR); \
            Sand_AddVertex(&g_sand.vertices[Sand_GetIndex(x, z + 1)], x * gCell0s, 0.0f, \
                           (z + 1) * gCell0s, x * -TEXTURE_PER_METRE * gCell0s, \
                           (z + 1) * TEXTURE_PER_METRE * gCell0s, STRIP_COLOR); \
        } \
    }

/* Works out the grids, allocates the model and fills it with the strips of the finest grid, in NUM_COLUMNS
   columns. g_sand.texture has to be set before. */
void Sand_BuildMesh(void) {
    int halfX;
    int halfZ;
    int x0;
    int x1;
    int x2;
    int x3;
    int x;
    int z;

    Sand_WorkOutGrids();
    halfX = g_sand.halfSizes[0][0];
    halfZ = g_sand.halfSizes[0][1];
    Sand_Allocate();
    for (z = -halfZ; z <= halfZ; z++) {
        for (x = -halfX; x <= halfX; x++) {
            g_sand.numVertices++;
        }
    }
    g_sand.numVtxCell0 = g_sand.numVertices;
    x0 = g_sand.range.x0;
    x3 = g_sand.range.x1;
    x1 = x0 + (x3 - x0) / NUM_COLUMNS;
    x2 = x1 + (x3 - x0) / NUM_COLUMNS;
    Sand_BeginPart();
    ADD_COLUMN(x0, x1)
    ADD_COLUMN(x1, x2)
    ADD_COLUMN(x2, x3)
    g_sand.shape.numParts1 = g_sand.shape.numParts;
    Sand_LinkNeighbours();
}

/* Notes the six neighbours of each vertex of the finest grid. Those on its edges are left out: all their
   neighbours stay vertex 0, as Sand_Allocate() left them. */
static void Sand_LinkNeighbours(void) {
    int x;
    int z;
    u16 index;

    for (x = -g_sand.halfSizes[0][0] + 1; x < g_sand.halfSizes[0][0]; x++) {
        for (z = -g_sand.halfSizes[0][1] + 1; z < g_sand.halfSizes[0][1]; z++) {
            index = Sand_GetIndex(x, z);
            g_sand.vertices[index].neighbours[0] = Sand_GetIndex(x, z + 1);
            g_sand.vertices[index].neighbours[1] = Sand_GetIndex(x + 1, z);
            g_sand.vertices[index].neighbours[2] = Sand_GetIndex(x + 1, z - 1);
            g_sand.vertices[index].neighbours[3] = Sand_GetIndex(x, z - 1);
            g_sand.vertices[index].neighbours[4] = Sand_GetIndex(x - 1, z);
            // BUG: (x - 1, z + 1) was meant: Sand_WorkOutKinds() prepares the slope of this neighbour for it.
            // The light of the vertex, and how steep it may get, come out a little wrong.
            g_sand.vertices[index].neighbours[5] = Sand_GetIndex(x - 1, z - 1);
            g_sand.vertices[index].flags = 0;
        }
    }
}

#define ADD_VERTEX(getIndex, x, z, size) \
    Sand_AddVertex(&g_sand.vertices[getIndex(x, z)], (x) * size, 0.0f, (z) * size, \
                   (x) * -TEXTURE_PER_METRE * size, (z) * TEXTURE_PER_METRE * size, s_squareColor)

/* Adds a square of the middle grid, as two triangles. Nothing calls it. */
static void Sand_AddMiddleSquare(int x, int z) {
    Sand_BeginStrip(3);
    ADD_VERTEX(Sand_GetIndex2, x, z, gCell1s);
    ADD_VERTEX(Sand_GetIndex2, x, z + 1, gCell1s);
    ADD_VERTEX(Sand_GetIndex2, x + 1, z + 1, gCell1s);
    Sand_BeginStrip(3);
    ADD_VERTEX(Sand_GetIndex2, x + 1, z + 1, gCell1s);
    ADD_VERTEX(Sand_GetIndex2, x + 1, z, gCell1s);
    ADD_VERTEX(Sand_GetIndex2, x, z, gCell1s);
}

/* Adds a square of the coarsest grid, as two triangles. Nothing calls it. */
static void Sand_AddCoarseSquare(int x, int z) {
    Sand_BeginStrip(3);
    ADD_VERTEX(Sand_GetIndex3, x, z, s_cell);
    ADD_VERTEX(Sand_GetIndex3, x, z + 1, s_cell);
    ADD_VERTEX(Sand_GetIndex3, x + 1, z + 1, s_cell);
    Sand_BeginStrip(3);
    ADD_VERTEX(Sand_GetIndex3, x + 1, z + 1, s_cell);
    ADD_VERTEX(Sand_GetIndex3, x + 1, z, s_cell);
    ADD_VERTEX(Sand_GetIndex3, x, z, s_cell);
}

// The side of a square that touches the finer grid
typedef enum {
    SAND_SIDE_LOW_Z = 1,
    SAND_SIDE_HIGH_Z,
    SAND_SIDE_HIGH_X,
    SAND_SIDE_LOW_X
} eSandSide;

#define ADD_CORNER(i) \
    Sand_AddVertex(vertices[i], xs[i], 0.0f, zs[i], xs[i] * -TEXTURE_PER_METRE, zs[i] * TEXTURE_PER_METRE, \
                   s_squareColor)

#define ADD_TRIANGLE(a, b, c) \
    Sand_BeginStrip(3); \
    ADD_CORNER(a); \
    ADD_CORNER(b); \
    ADD_CORNER(c)

/* Adds a square of the middle grid that has one more vertex on a side, where the finest one begins. Nothing
   calls it. */
static void Sand_AddMiddleSideSquare(int x, int z, eSandSide side) {
    sSandVertex *vertices[5];
    f32 xs[5];
    f32 zs[5];

    vertices[0] = &g_sand.vertices[Sand_GetIndex2(x, z)];
    vertices[1] = &g_sand.vertices[Sand_GetIndex2(x, z + 1)];
    vertices[2] = &g_sand.vertices[Sand_GetIndex2(x + 1, z + 1)];
    vertices[3] = &g_sand.vertices[Sand_GetIndex2(x + 1, z)];
    xs[0] = x * gCell1s;
    zs[0] = z * gCell1s;
    xs[1] = x * gCell1s;
    zs[1] = (z + 1) * gCell1s;
    xs[2] = (x + 1) * gCell1s;
    zs[2] = (z + 1) * gCell1s;
    xs[3] = (x + 1) * gCell1s;
    zs[3] = z * gCell1s;
    switch (side) {
    case SAND_SIDE_LOW_Z:
        vertices[4] = &g_sand.vertices[Sand_GetIndex(x * 2 + 1, z * 2)];
        xs[4] = (x * 2 + 1) * gCell0s;
        zs[4] = z * 2 * gCell0s;
        ADD_TRIANGLE(0, 1, 4);
        ADD_TRIANGLE(1, 2, 4);
        ADD_TRIANGLE(2, 3, 4);
        break;

    case SAND_SIDE_HIGH_Z:
        vertices[4] = &g_sand.vertices[Sand_GetIndex(x * 2 + 1, (z + 1) * 2)];
        xs[4] = (x * 2 + 1) * gCell0s;
        zs[4] = (z + 1) * 2 * gCell0s;
        ADD_TRIANGLE(0, 1, 4);
        ADD_TRIANGLE(0, 4, 3);
        ADD_TRIANGLE(2, 3, 4);
        break;

    case SAND_SIDE_HIGH_X:
        vertices[4] = &g_sand.vertices[Sand_GetIndex((x + 1) * 2, z * 2 + 1)];
        xs[4] = (x + 1) * 2 * gCell0s;
        zs[4] = (z * 2 + 1) * gCell0s;
        ADD_TRIANGLE(0, 1, 4);
        ADD_TRIANGLE(1, 2, 4);
        ADD_TRIANGLE(0, 4, 3);
        break;

    case SAND_SIDE_LOW_X:
        vertices[4] = &g_sand.vertices[Sand_GetIndex(x * 2, z * 2 + 1)];
        xs[4] = x * 2 * gCell0s;
        zs[4] = (z * 2 + 1) * gCell0s;
        ADD_TRIANGLE(2, 3, 4);
        ADD_TRIANGLE(1, 2, 4);
        ADD_TRIANGLE(0, 4, 3);
        break;
    }
}

/* Adds a square of the coarsest grid that has one more vertex on a side, where the middle one begins. Nothing
   calls it. */
static void Sand_AddCoarseSideSquare(int x, int z, eSandSide side) {
    sSandVertex *vertices[5];
    f32 xs[5];
    f32 zs[5];

    vertices[0] = &g_sand.vertices[Sand_GetIndex3(x, z)];
    vertices[1] = &g_sand.vertices[Sand_GetIndex3(x, z + 1)];
    vertices[2] = &g_sand.vertices[Sand_GetIndex3(x + 1, z + 1)];
    vertices[3] = &g_sand.vertices[Sand_GetIndex3(x + 1, z)];
    xs[0] = x * s_cell;
    zs[0] = z * s_cell;
    xs[1] = x * s_cell;
    zs[1] = (z + 1) * s_cell;
    xs[2] = (x + 1) * s_cell;
    zs[2] = (z + 1) * s_cell;
    xs[3] = (x + 1) * s_cell;
    zs[3] = z * s_cell;
    switch (side) {
    case SAND_SIDE_LOW_Z:
        vertices[4] = &g_sand.vertices[Sand_GetIndex2(x * 2 + 1, z * 2)];
        xs[4] = (x * 2 + 1) * gCell1s;
        zs[4] = z * 2 * gCell1s;
        ADD_TRIANGLE(0, 1, 4);
        ADD_TRIANGLE(1, 2, 4);
        ADD_TRIANGLE(2, 3, 4);
        break;

    case SAND_SIDE_HIGH_Z:
        vertices[4] = &g_sand.vertices[Sand_GetIndex2(x * 2 + 1, (z + 1) * 2)];
        xs[4] = (x * 2 + 1) * gCell1s;
        zs[4] = (z + 1) * 2 * gCell1s;
        ADD_TRIANGLE(0, 1, 4);
        ADD_TRIANGLE(0, 4, 3);
        ADD_TRIANGLE(2, 3, 4);
        break;

    case SAND_SIDE_HIGH_X:
        vertices[4] = &g_sand.vertices[Sand_GetIndex2((x + 1) * 2, z * 2 + 1)];
        xs[4] = (x + 1) * 2 * gCell1s;
        zs[4] = (z * 2 + 1) * gCell1s;
        ADD_TRIANGLE(0, 1, 4);
        ADD_TRIANGLE(1, 2, 4);
        ADD_TRIANGLE(0, 4, 3);
        break;

    case SAND_SIDE_LOW_X:
        vertices[4] = &g_sand.vertices[Sand_GetIndex2(x * 2, z * 2 + 1)];
        xs[4] = x * 2 * gCell1s;
        zs[4] = (z * 2 + 1) * gCell1s;
        ADD_TRIANGLE(2, 3, 4);
        ADD_TRIANGLE(1, 2, 4);
        ADD_TRIANGLE(0, 4, 3);
        break;
    }
}

#define SET_EDGE(i, toX, toZ) \
    kind->edges[i].x = toX; \
    kind->edges[i].z = toZ

#define NORMALIZE_EDGES(count) \
    for (i = 0; i < count; i++) { \
        Vec3_NormalizeFast(&kind->edges[i]); \
    }

/* Works out the slopes and the directions of each kind of vertex. Three are wrong in the original: the fourth
   edge of ..._HALFWAY_LOW_Z has its x and z exchanged, and the first one of ..._HALFWAY_LOW_X and of
   ..._HALFWAY_HIGH_X goes along x and not along z. */
void Sand_WorkOutKinds(void) {
    f32 diagonal00 = 1.0f / Float_Sqrt(2.0f * gCell0s * gCell0s);
    f32 diagonal11 = 1.0f / Float_Sqrt(2.0f * gCell1s * gCell1s);
    f32 diagonal22 = 1.0f / Float_Sqrt(2.0f * s_cell * s_cell);
    f32 diagonal01 = 1.0f / Float_Sqrt(gCell0s * gCell0s + gCell1s * gCell1s);
    f32 diagonal12 = 1.0f / Float_Sqrt(gCell1s * gCell1s + s_cell * s_cell);
    sSandKind *kind;
    u32 i;

    kind = &g_sandKindList[SAND_KIND_FINE];
    kind->slopes[0] = kind->slopes[1] = kind->slopes[3] = kind->slopes[4] = 1.0f / gCell0s;
    kind->slopes[2] = kind->slopes[5] = diagonal00;
    SET_EDGE(0, 0.0f, gCell0s);
    SET_EDGE(1, gCell0s, 0.0f);
    SET_EDGE(2, gCell0s, -gCell0s);
    SET_EDGE(3, 0.0f, -gCell0s);
    SET_EDGE(4, -gCell0s, 0.0f);
    SET_EDGE(5, -gCell0s, gCell0s);
    for (i = 0; i < 6; i++) {
        kind->edges[i].y = 0.0f;
        Vec3_NormalizeFast(&kind->edges[i]);
    }

    kind = &g_sandKindList[SAND_KIND_MIDDLE];
    kind->slopes[0] = kind->slopes[1] = kind->slopes[3] = kind->slopes[4] = 1.0f / gCell1s;
    kind->slopes[2] = kind->slopes[5] = diagonal11;
    SET_EDGE(0, 0.0f, gCell1s);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, gCell1s, -gCell1s);
    SET_EDGE(3, 0.0f, -gCell1s);
    SET_EDGE(4, -gCell1s, 0.0f);
    SET_EDGE(5, -gCell1s, gCell1s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_COARSE];
    kind->slopes[0] = kind->slopes[1] = kind->slopes[3] = kind->slopes[4] = 1.0f / s_cell;
    kind->slopes[2] = kind->slopes[5] = diagonal22;
    SET_EDGE(0, 0.0f, s_cell);
    SET_EDGE(1, s_cell, 0.0f);
    SET_EDGE(2, s_cell, -s_cell);
    SET_EDGE(3, 0.0f, -s_cell);
    SET_EDGE(4, -s_cell, 0.0f);
    SET_EDGE(5, -s_cell, s_cell);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_FINE_LOW_X_HIGH_Z];
    kind->slopes[0] = kind->slopes[4] = 1.0f / gCell1s;
    kind->slopes[1] = kind->slopes[3] = 1.0f / gCell0s;
    kind->slopes[5] = diagonal11;
    kind->slopes[2] = diagonal00;
    SET_EDGE(0, 0.0f, gCell1s);
    SET_EDGE(1, gCell0s, 0.0f);
    SET_EDGE(2, gCell0s, -gCell0s);
    SET_EDGE(3, 0.0f, -gCell0s);
    SET_EDGE(4, -gCell1s, 0.0f);
    SET_EDGE(5, -gCell1s, gCell1s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_FINE_HIGH_X_HIGH_Z];
    kind->slopes[0] = kind->slopes[1] = 1.0f / gCell1s;
    kind->slopes[2] = kind->slopes[3] = 1.0f / gCell0s;
    SET_EDGE(0, 0.0f, gCell1s);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, 0.0f, -gCell0s);
    SET_EDGE(3, -gCell0s, 0.0f);
    NORMALIZE_EDGES(4)

    kind = &g_sandKindList[SAND_KIND_FINE_LOW_X_LOW_Z];
    kind->slopes[2] = kind->slopes[3] = 1.0f / gCell1s;
    kind->slopes[0] = kind->slopes[1] = 1.0f / gCell0s;
    SET_EDGE(0, 0.0f, gCell0s);
    SET_EDGE(1, gCell0s, 0.0f);
    SET_EDGE(2, 0.0f, -gCell1s);
    SET_EDGE(3, -gCell1s, 0.0f);
    NORMALIZE_EDGES(4)

    kind = &g_sandKindList[SAND_KIND_FINE_HIGH_X_LOW_Z];
    kind->slopes[1] = kind->slopes[3] = 1.0f / gCell1s;
    kind->slopes[0] = kind->slopes[4] = 1.0f / gCell0s;
    kind->slopes[2] = diagonal11;
    kind->slopes[5] = diagonal00;
    SET_EDGE(0, 0.0f, gCell0s);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, gCell1s, -gCell1s);
    SET_EDGE(3, 0.0f, -gCell1s);
    SET_EDGE(4, -gCell0s, 0.0f);
    SET_EDGE(5, -gCell0s, gCell0s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_LOW_X_HIGH_Z];
    kind->slopes[0] = kind->slopes[4] = 1.0f / s_cell;
    kind->slopes[1] = kind->slopes[3] = 1.0f / gCell1s;
    kind->slopes[5] = diagonal22;
    kind->slopes[2] = diagonal11;
    SET_EDGE(0, 0.0f, s_cell);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, gCell1s, -gCell1s);
    SET_EDGE(3, 0.0f, -gCell1s);
    SET_EDGE(4, -s_cell, 0.0f);
    SET_EDGE(5, -s_cell, s_cell);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_HIGH_X_HIGH_Z];
    kind->slopes[0] = kind->slopes[1] = 1.0f / s_cell;
    kind->slopes[2] = kind->slopes[3] = 1.0f / gCell1s;
    SET_EDGE(0, 0.0f, s_cell);
    SET_EDGE(1, s_cell, 0.0f);
    SET_EDGE(2, 0.0f, -gCell1s);
    SET_EDGE(3, -gCell1s, 0.0f);
    NORMALIZE_EDGES(4)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_LOW_X_LOW_Z];
    kind->slopes[2] = kind->slopes[3] = 1.0f / s_cell;
    kind->slopes[0] = kind->slopes[1] = 1.0f / gCell1s;
    SET_EDGE(0, 0.0f, gCell1s);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, 0.0f, -s_cell);
    SET_EDGE(3, -s_cell, 0.0f);
    NORMALIZE_EDGES(4)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_HIGH_X_LOW_Z];
    kind->slopes[1] = kind->slopes[3] = 1.0f / s_cell;
    kind->slopes[0] = kind->slopes[4] = 1.0f / gCell1s;
    kind->slopes[2] = diagonal22;
    kind->slopes[5] = diagonal11;
    SET_EDGE(0, 0.0f, gCell1s);
    SET_EDGE(1, s_cell, 0.0f);
    SET_EDGE(2, s_cell, -s_cell);
    SET_EDGE(3, 0.0f, -s_cell);
    SET_EDGE(4, -gCell1s, 0.0f);
    SET_EDGE(5, -gCell1s, gCell1s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_FINE_HALFWAY_HIGH_Z];
    kind->slopes[1] = kind->slopes[3] = kind->slopes[4] = 1.0f / gCell0s;
    kind->slopes[2] = diagonal00;
    kind->slopes[0] = kind->slopes[5] = diagonal01;
    SET_EDGE(0, gCell0s, gCell1s);
    SET_EDGE(1, gCell0s, 0.0f);
    SET_EDGE(2, gCell0s, -gCell0s);
    SET_EDGE(3, 0.0f, -gCell0s);
    SET_EDGE(4, -gCell0s, 0.0f);
    SET_EDGE(5, -gCell0s, gCell1s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_FINE_HALFWAY_LOW_Z];
    kind->slopes[0] = kind->slopes[1] = kind->slopes[4] = 1.0f / gCell0s;
    kind->slopes[5] = diagonal00;
    kind->slopes[2] = kind->slopes[3] = diagonal01;
    SET_EDGE(0, 0.0f, gCell0s);
    SET_EDGE(1, gCell0s, 0.0f);
    SET_EDGE(2, gCell0s, -gCell1s);
    SET_EDGE(3, -gCell1s, -gCell0s);
    SET_EDGE(4, -gCell0s, 0.0f);
    SET_EDGE(5, -gCell0s, gCell0s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_FINE_HALFWAY_LOW_X];
    kind->slopes[0] = kind->slopes[1] = kind->slopes[3] = 1.0f / gCell0s;
    kind->slopes[2] = diagonal00;
    kind->slopes[4] = kind->slopes[5] = diagonal01;
    SET_EDGE(0, gCell0s, 0.0f);
    SET_EDGE(1, gCell0s, 0.0f);
    SET_EDGE(2, gCell0s, -gCell0s);
    SET_EDGE(3, 0.0f, -gCell0s);
    SET_EDGE(4, -gCell1s, -gCell0s);
    SET_EDGE(5, -gCell1s, gCell0s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_FINE_HALFWAY_HIGH_X];
    kind->slopes[0] = kind->slopes[3] = kind->slopes[4] = 1.0f / gCell0s;
    kind->slopes[5] = diagonal00;
    kind->slopes[1] = kind->slopes[2] = diagonal01;
    SET_EDGE(0, gCell0s, 0.0f);
    SET_EDGE(1, gCell1s, gCell0s);
    SET_EDGE(2, gCell1s, -gCell0s);
    SET_EDGE(3, 0.0f, -gCell0s);
    SET_EDGE(4, -gCell0s, 0.0f);
    SET_EDGE(5, -gCell0s, gCell0s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_HALFWAY_HIGH_Z];
    kind->slopes[1] = kind->slopes[3] = kind->slopes[4] = 1.0f / gCell1s;
    kind->slopes[2] = diagonal11;
    kind->slopes[0] = kind->slopes[5] = diagonal12;
    SET_EDGE(0, gCell1s, s_cell);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, gCell1s, -gCell1s);
    SET_EDGE(3, 0.0f, -gCell1s);
    SET_EDGE(4, -gCell1s, 0.0f);
    SET_EDGE(5, -gCell1s, s_cell);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_HALFWAY_LOW_Z];
    kind->slopes[0] = kind->slopes[1] = kind->slopes[4] = 1.0f / gCell1s;
    kind->slopes[5] = diagonal11;
    kind->slopes[2] = kind->slopes[3] = diagonal12;
    SET_EDGE(0, 0.0f, gCell1s);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, gCell1s, -s_cell);
    SET_EDGE(3, -s_cell, -gCell1s);
    SET_EDGE(4, -gCell1s, 0.0f);
    SET_EDGE(5, -gCell1s, gCell1s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_HALFWAY_LOW_X];
    kind->slopes[0] = kind->slopes[1] = kind->slopes[3] = 1.0f / gCell1s;
    kind->slopes[2] = diagonal11;
    kind->slopes[4] = kind->slopes[5] = diagonal12;
    SET_EDGE(0, gCell1s, 0.0f);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, gCell1s, -gCell1s);
    SET_EDGE(3, 0.0f, -gCell1s);
    SET_EDGE(4, -s_cell, -gCell1s);
    SET_EDGE(5, -s_cell, gCell1s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_HALFWAY_HIGH_X];
    kind->slopes[0] = kind->slopes[3] = kind->slopes[4] = 1.0f / gCell1s;
    kind->slopes[5] = diagonal11;
    kind->slopes[1] = kind->slopes[2] = diagonal12;
    SET_EDGE(0, gCell1s, 0.0f);
    SET_EDGE(1, s_cell, gCell1s);
    SET_EDGE(2, s_cell, -gCell1s);
    SET_EDGE(3, 0.0f, -gCell1s);
    SET_EDGE(4, -gCell1s, 0.0f);
    SET_EDGE(5, -gCell1s, gCell1s);
    NORMALIZE_EDGES(6)

    kind = &g_sandKindList[SAND_KIND_FINE_HIGH_Z];
    kind->slopes[0] = 1.0f / gCell1s;
    kind->slopes[1] = kind->slopes[3] = kind->slopes[4] = 1.0f / gCell0s;
    kind->slopes[2] = diagonal00;
    SET_EDGE(0, 0.0f, gCell1s);
    SET_EDGE(1, gCell0s, 0.0f);
    SET_EDGE(2, gCell0s, -gCell0s);
    SET_EDGE(3, 0.0f, -gCell0s);
    SET_EDGE(4, -gCell0s, 0.0f);
    NORMALIZE_EDGES(5)

    kind = &g_sandKindList[SAND_KIND_FINE_LOW_Z];
    kind->slopes[2] = 1.0f / gCell1s;
    kind->slopes[0] = kind->slopes[1] = kind->slopes[3] = 1.0f / gCell0s;
    kind->slopes[4] = diagonal00;
    SET_EDGE(0, 0.0f, gCell0s);
    SET_EDGE(1, gCell0s, 0.0f);
    SET_EDGE(2, 0.0f, -gCell1s);
    SET_EDGE(3, -gCell0s, 0.0f);
    SET_EDGE(4, -gCell0s, gCell0s);
    NORMALIZE_EDGES(5)

    kind = &g_sandKindList[SAND_KIND_FINE_LOW_X];
    kind->slopes[4] = 1.0f / gCell1s;
    kind->slopes[0] = kind->slopes[1] = kind->slopes[3] = 1.0f / gCell0s;
    kind->slopes[2] = diagonal00;
    SET_EDGE(0, 0.0f, gCell0s);
    SET_EDGE(1, gCell0s, 0.0f);
    SET_EDGE(2, gCell0s, -gCell0s);
    SET_EDGE(3, 0.0f, -gCell0s);
    SET_EDGE(4, -gCell1s, 0.0f);
    NORMALIZE_EDGES(5)

    kind = &g_sandKindList[SAND_KIND_FINE_HIGH_X];
    kind->slopes[1] = 1.0f / gCell1s;
    kind->slopes[0] = kind->slopes[2] = kind->slopes[3] = 1.0f / gCell0s;
    kind->slopes[4] = diagonal00;
    SET_EDGE(0, 0.0f, gCell0s);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, 0.0f, -gCell0s);
    SET_EDGE(3, -gCell0s, 0.0f);
    SET_EDGE(4, -gCell0s, gCell0s);
    NORMALIZE_EDGES(5)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_HIGH_Z];
    kind->slopes[0] = 1.0f / s_cell;
    kind->slopes[1] = kind->slopes[3] = kind->slopes[4] = 1.0f / gCell1s;
    kind->slopes[2] = diagonal11;
    SET_EDGE(0, 0.0f, s_cell);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, gCell1s, -gCell1s);
    SET_EDGE(3, 0.0f, -gCell1s);
    SET_EDGE(4, -gCell1s, 0.0f);
    NORMALIZE_EDGES(5)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_LOW_Z];
    kind->slopes[2] = 1.0f / s_cell;
    kind->slopes[0] = kind->slopes[1] = kind->slopes[3] = 1.0f / gCell1s;
    kind->slopes[4] = diagonal11;
    SET_EDGE(0, 0.0f, gCell1s);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, 0.0f, -s_cell);
    SET_EDGE(3, -gCell1s, 0.0f);
    SET_EDGE(4, -gCell1s, gCell1s);
    NORMALIZE_EDGES(5)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_LOW_X];
    kind->slopes[4] = 1.0f / s_cell;
    kind->slopes[0] = kind->slopes[1] = kind->slopes[3] = 1.0f / gCell1s;
    kind->slopes[2] = diagonal11;
    SET_EDGE(0, 0.0f, gCell1s);
    SET_EDGE(1, gCell1s, 0.0f);
    SET_EDGE(2, gCell1s, -gCell1s);
    SET_EDGE(3, 0.0f, -gCell1s);
    SET_EDGE(4, -s_cell, 0.0f);
    NORMALIZE_EDGES(5)

    kind = &g_sandKindList[SAND_KIND_MIDDLE_HIGH_X];
    kind->slopes[1] = 1.0f / s_cell;
    kind->slopes[0] = kind->slopes[2] = kind->slopes[3] = 1.0f / gCell1s;
    kind->slopes[4] = diagonal11;
    SET_EDGE(0, 0.0f, gCell1s);
    SET_EDGE(1, s_cell, 0.0f);
    SET_EDGE(2, 0.0f, -gCell1s);
    SET_EDGE(3, -gCell1s, 0.0f);
    SET_EDGE(4, -gCell1s, gCell1s);
    NORMALIZE_EDGES(5)
}

/* The index of a vertex of the finest grid. */
static u16 Sand_GetIndex(int x, int z) {
    u32 column = x + g_sand.halfSizes[0][0];
    u32 row = z + g_sand.halfSizes[0][1];

    return row * (g_sand.halfSizes[0][0] * 2 + 1) + column;
}

/* The index in sSand.vertices of a vertex of the middle grid. */
static u16 Sand_GetIndex2(int x, int z) {
    return g_sand.grids[0][(x + g_sand.halfSizes[1][0]) * g_sand.gridWidths[0]
                               + (z + g_sand.halfSizes[1][1])];
}

/* The index in sSand.vertices of a vertex of the coarsest grid. */
static u16 Sand_GetIndex3(int x, int z) {
    return g_sand.grids[1][(x + g_sand.halfSizes[2][0]) * g_sand.gridWidths[1]
                               + (z + g_sand.halfSizes[2][1])];
}

/* Nothing calls it; always 0. (prototype name) */
u16 VB_Sand_GetCellVtxIdx(f32 x, f32 z) {
    return 0;
}

/* The vertices of a rectangle, kept away from the edges. Returns FALSE if it is empty. */
static int Sand_GetArea(sSandArea *area, f32 x0, f32 z0, f32 x1, f32 z1) {
    if (x1 < x0) {
        return FALSE;
    }
    if (z1 < z0) {
        return FALSE;
    }
    memset(area, 0, sizeof(*area));
    area->firstX[0] = x0 * g_sand.cellsPerMetreZ[0];
    area->firstZ[0] = z0 * g_sand.cellsPerMetreZ[0];
    area->lastX[0] = (int)(x1 * g_sand.cellsPerMetreZ[0]) + 1;
    area->lastZ[0] = (int)(z1 * g_sand.cellsPerMetreZ[0]) + 1;
    if (x0 < 0.0f) {
        area->firstX[0]--;
    }
    if (z0 < 0.0f) {
        area->firstZ[0]--;
    }
    if (x1 < 0.0f) {
        area->lastX[0]--;
    }
    if (z1 < 0.0f) {
        area->lastZ[0]--;
    }
    if (area->firstX[0] < 1 - g_sand.limitsX[0]) {
        area->firstX[0] = 1 - g_sand.limitsX[0];
    }
    if (area->firstZ[0] < 1 - g_sand.limitsZ[0]) {
        area->firstZ[0] = 1 - g_sand.limitsZ[0];
    }
    if (area->lastX[0] > g_sand.limitsX[0] - 1) {
        area->lastX[0] = g_sand.limitsX[0] - 1;
    }
    if (area->lastZ[0] > g_sand.limitsZ[0] - 1) {
        area->lastZ[0] = g_sand.limitsZ[0] - 1;
    }
    return TRUE;
}

void Sand_Draw(void) {
    Rdr_ShapeRender(&g_sand.shape, &g_mat33Identity, &g_vec3Zero);
}

/* The highest of the ripples at a place, from 0 to 80. *isNew places them at random first, and is cleared.
   Nothing calls it. */
s16 Sand_GetRipple(f32 x, f32 z, int *isNew) {
    static sSandRipple ripples[NUM_RIPPLES];
    f32 max;
    u8 i;

    if (*isNew) {
        *isNew = FALSE;
        for (i = 0; i < NUM_RIPPLES; i++) {
            ripples[i].x = (Random_GetMatchFloat() - 0.5f) * 1.7f * gOuterCourt.x;
            ripples[i].z = (Random_GetMatchFloat() - 0.5f) * 1.7f * gOuterCourt.z;
            ripples[i].height = Random_GetMatchFloat();
            ripples[i].radius = (Random_GetMatchFloat() + 1.0f) * 20.0f;
        }
    }
    max = 0.0f;
    for (i = 0; i < NUM_RIPPLES; i++) {
        f32 dx = x - ripples[i].x;
        f32 dz = z - ripples[i].z;
        f32 distance = Float_Sqrt(dx * dx + dz * dz) / ripples[i].radius;

        if (distance < 2.0f) {
            f32 height = (Angle_Cos(Angle_FromRadians(distance)) + 1.0f) * ripples[i].height;

            if (height > max) {
                max = height;
            }
        }
    }
    return max * 40.0f;
}

/* Nothing calls it. */
void func_0010AE78(void) {
}

/* Makes the sand flat. */
static void Sand_Reset(void) {
    sShape *shape = &g_sand.shape;
    u16 i;
    u16 j;

    for (i = 0; i < g_sand.numVertices; i++) {
        sSandVertex *vertex = &g_sand.vertices[i];
        s8 level = SAND_REST_LEVEL;

        g_sand.vertices[i].shiftX = 0;
        g_sand.vertices[i].level = level;
        g_sand.vertices[i].shiftZ = 0;
        for (j = 0; j < vertex->numCopies; j++) {
            sVec3Quad *position = &shape->positions[vertex->positions[j]];

            position->xyz.y = level * SAND_LEVEL_HEIGHT;
        }
    }
    for (i = 0; i < g_sand.numVertices; i++) {
        Sand_LightVertex(i);
    }
}

/* Makes the marks shallower: what is left is a quarter. */
void Sand_Smooth(void) {
    sShape *shape = &g_sand.shape;
    u16 i;
    u16 j;

    for (i = 0; i < g_sand.numVertices; i++) {
        sSandVertex *vertex = &g_sand.vertices[i];

        if (s_numNeighbours[vertex->flags & SAND_KIND_MASK] == 6) {
            s8 level;
            s16 value = (int)((vertex->level - (f32)SAND_REST_LEVEL) * 0.25f) + SAND_REST_LEVEL;

            value = MIN(value, 127);
            value = MAX(value, -127);
            level = value;
            g_sand.vertices[i].shiftX = 0;
            g_sand.vertices[i].level = level;
            g_sand.vertices[i].shiftZ = 0;
            for (j = 0; j < vertex->numCopies; j++) {
                sVec3Quad *position = &shape->positions[vertex->positions[j]];

                position->xyz.y = level * SAND_LEVEL_HEIGHT;
            }
        }
    }
    for (i = 0; i < g_sand.numVertices; i++) {
        Sand_LightVertex(i);
    }
}

// Towards one of the neighbours
#define SAND_SLOPE(vertex, kind, neighbour) \
    ((g_sand.vertices[(vertex)->neighbours[neighbour]].level - (vertex)->level) * SAND_LEVEL_HEIGHT \
     * (kind)->slopes[neighbour])

/* Works out the color of a vertex, and gives it to its copies. */
static void Sand_LightVertex(u16 index) {
    sSandVertex *vertex = &g_sand.vertices[index];
    sShape *shape = &g_sand.shape;
    sSandKind *kind = &g_sandKindList[vertex->flags & SAND_KIND_MASK];
    int last = s_numNeighbours[vertex->flags & SAND_KIND_MASK] - 1;
    sVec3 normal;
    sVec3 a;
    sVec3 b;
    sVec3 cross;
    f32 slopes[SAND_NEIGHBOURS];
    f32 light;
    s16 red;
    s16 green;
    s16 blue;
    u16 i;

    normal.x = normal.y = normal.z = 0.0f;
    slopes[0] = SAND_SLOPE(vertex, kind, 0);
    slopes[1] = SAND_SLOPE(vertex, kind, 1);
    slopes[2] = SAND_SLOPE(vertex, kind, 2);
    slopes[3] = SAND_SLOPE(vertex, kind, 3);
    slopes[4] = SAND_SLOPE(vertex, kind, 4);
    slopes[5] = SAND_SLOPE(vertex, kind, 5);
    for (i = 0; i < last; i++) {
        Vec3_Set(&a, kind->edges[i].x, slopes[i], kind->edges[i].z);
        Vec3_Set(&b, kind->edges[i + 1].x, slopes[i + 1], kind->edges[i + 1].z);
        Vec3_Cross(&cross, &b, &a);
        Vec3_NormalizeFast(&cross);
        Vec3_Offset(&normal, &cross);
    }
    Vec3_Set(&a, kind->edges[i].x, slopes[i], kind->edges[i].z);
    Vec3_Set(&b, kind->edges[0].x, slopes[0], kind->edges[0].z);
    Vec3_Cross(&cross, &b, &a);
    Vec3_NormalizeFast(&cross);
    Vec3_Offset(&normal, &cross);
    Vec3_NormalizeFast(&normal);
    light = Vec3_Dot(&normal, &g_rdr.lights->directions[0]);
    if (light < 0.0f) {
        light = 0.0f;
    }
    red = g_rdr.lights->colors[0].x * light;
    green = g_rdr.lights->colors[0].y * light;
    blue = g_rdr.lights->colors[0].z * light;
    red += (u16)g_sandAmbientColor.x;
    green += (u16)g_sandAmbientColor.y;
    blue += (u16)g_sandAmbientColor.z;
    red = MAX(red, 0);
    green = MAX(green, 0);
    blue = MAX(blue, 0);
    red = MIN(red, 127);
    green = MIN(green, 127);
    blue = MIN(blue, 127);
    if (vertex->numCopies > g_sandMaxCopies) {
        g_sandMaxCopies = vertex->numCopies;
    }
    for (i = 0; i < vertex->numCopies; i++) {
        u32 *color = &shape->colors[vertex->colors[i]];

        *color = Color_Pack(255, red, green, blue);
    }
}

/* Has a vertex and its neighbours lit again at the end of the frame. BUG: a neighbour that does not fit in
   the list keeps SAND_CHANGED, which is only cleared from the list: it is never lit again by this. */
static void Sand_AddChanged(sSandVertex *vertex, u16 index) {
    u32 i;

    if (g_sand.numChanged > g_sand.maxChanged) {
        g_sand.maxChanged = g_sand.numChanged;
    }
    if (g_sand.numChanged >= SAND_MAX_CHANGED) {
        return;
    }
    if (vertex->flags & SAND_CHANGED) {
        return;
    }
    vertex->flags |= SAND_CHANGED;
    g_sand.changed[g_sand.numChanged++] = index;
    for (i = 0; i < s_numNeighbours[vertex->flags & SAND_KIND_MASK]; i++) {
        u16 neighbourIndex = vertex->neighbours[i];
        sSandVertex *neighbour = &g_sand.vertices[neighbourIndex];

        if (!(neighbour->flags & SAND_CHANGED)) {
            neighbour->flags |= SAND_CHANGED;
            if (g_sand.numChanged > g_sand.maxChanged) {
                g_sand.maxChanged = g_sand.numChanged;
            }
            if (g_sand.numChanged >= SAND_MAX_CHANGED) {
                return;
            }
            g_sand.changed[g_sand.numChanged++] = neighbourIndex;
        }
    }
}

/* Pushes a vertex, and its copies with it. BUG: if `levels` is 0 the copies go to height 0, and not to that
   of its level. */
static void Sand_MoveVertex(u16 index, s8 shiftX, s8 levels, s8 shiftZ) {
    sSandVertex *vertex;
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    int level;
    int newX;
    int newZ;
    int changeX;
    int changeZ;

    vertex = &g_sand.vertices[index];
    if (shiftX) {
        newX = vertex->shiftX;
        newX += shiftX;
        newX = MAX(newX, -127);
        newX = MIN(newX, 127);
        changeX = newX - vertex->shiftX;
        vertex->shiftX = newX;
        x = changeX * SAND_SHIFT_SIZE;
    }
    if (levels) {
        u32 numNeighbours;
        u32 i;

        level = vertex->level;
        level += levels;
        level = MAX(level, -127);
        level = MIN(level, 127);
        vertex->level = level;
        numNeighbours = s_numNeighbours[vertex->flags & SAND_KIND_MASK];
        for (i = 0; i < numNeighbours; i++) {
            int neighbourLevel = g_sand.vertices[vertex->neighbours[i]].level;
            int slope = vertex->level - neighbourLevel;

            if (slope > SAND_MAX_SLOPE) {
                vertex->level += SAND_MAX_SLOPE - slope;
                break;
            } else if (slope < -SAND_MAX_SLOPE) {
                vertex->level += -SAND_MAX_SLOPE - slope;
                break;
            }
        }
        y = vertex->level * SAND_LEVEL_HEIGHT;
    }
    if (shiftZ) {
        newZ = vertex->shiftZ;
        newZ += shiftZ;
        newZ = MAX(newZ, -127);
        newZ = MIN(newZ, 127);
        changeZ = newZ - vertex->shiftZ;
        vertex->shiftZ = newZ;
        z += changeZ * SAND_SHIFT_SIZE;
    }
    if (shiftX || levels || shiftZ) {
        u32 i;
        sVec3Quad *position;
        sShape *shape = &g_sand.shape;

        for (i = 0; i < vertex->numCopies; i++) {
            position = &shape->positions[vertex->positions[i]];
            position->xyz.x += x;
            position->xyz.y = y;
            position->xyz.z += z;
        }
        Sand_AddChanged(vertex, index);
    }
}

/* Presses the sand down under a foot, and lifts it around. */
void Sand_Press(const sVec3 *position, f32 radius) {
    f32 radiusSq = radius * radius;
    f32 slope = 2.0f * s_pressDepth / ((s_outerPart - s_innerPart) * radiusSq);
    f32 shiftX;
    f32 shiftZ;
    int x;
    int z;
    u16 index;
    sVec3Quad *vertex;
    sVec3 delta;
    f32 distanceSq;
    f32 height;

    if (!Sand_GetArea(&g_sandArea, position->x - radius, position->z - radius, position->x + radius,
                      position->z + radius)) {
        return;
    }
    shiftX = s_maxShift * (Random_GetFloat() * 2.0f - 1.0f);
    shiftZ = s_maxShift * (Random_GetFloat() * 2.0f - 1.0f);
    for (x = g_sandArea.firstX[0]; x < g_sandArea.lastX[0] + 1; x++) {
        for (z = g_sandArea.firstZ[0]; z < g_sandArea.lastZ[0] + 1; z++) {
            index = Sand_GetIndex(x, z);
            vertex = &g_sand.shape.positions[g_sand.vertices[index].positions[0]];
            Vec3_Subtract(&delta, &vertex->xyz, position);
            distanceSq = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
            if (distanceSq < s_innerPart * radiusSq) {
                height = -s_pressDepth;
            } else if (distanceSq > s_outerPart * radiusSq) {
                height = 0.0f;
            } else {
                height = (distanceSq - s_innerPart * radiusSq) * slope - s_pressDepth;
            }
            if (height != 0.0f) {
                Sand_MoveVertex(index, shiftX * Random_GetFloat() / SAND_SHIFT_SIZE,
                                height / SAND_LEVEL_HEIGHT, shiftZ * Random_GetFloat() / SAND_SHIFT_SIZE);
            }
        }
    }
}

/* Presses the sand down under a ball, on the side where it goes. */
void Sand_PressTowards(const sVec3 *position, const sVec3 *velocity, f32 radius) {
    f32 radiusSq = radius * radius;
    f32 slope = 2.0f * s_pressDepth / ((s_outerPart - s_innerPart) * radiusSq);
    f32 shiftX;
    f32 shiftZ;
    int x;
    int z;
    u16 index;
    sVec3Quad *vertex;
    sVec3 delta;
    f32 distanceSq;
    f32 height;

    if (!Sand_GetArea(&g_sandArea, position->x - radius, position->z - radius, position->x + radius,
                      position->z + radius)) {
        return;
    }
    shiftX = s_maxShift * (Random_GetFloat() * 2.0f - 1.0f);
    shiftZ = s_maxShift * (Random_GetFloat() * 2.0f - 1.0f);
    for (x = g_sandArea.firstX[0]; x < g_sandArea.lastX[0] + 1; x++) {
        for (z = g_sandArea.firstZ[0]; z < g_sandArea.lastZ[0] + 1; z++) {
            index = Sand_GetIndex(x, z);
            vertex = &g_sand.shape.positions[g_sand.vertices[index].positions[0]];
            Vec3_Subtract(&delta, &vertex->xyz, position);
            if (Vec3_Dot(&delta, velocity) < 0.0f) {
                continue;
            }
            distanceSq = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
            if (distanceSq < s_innerPart * radiusSq) {
                height = -s_pressDepth;
            } else if (distanceSq > s_outerPart * radiusSq) {
                height = 0.0f;
            } else {
                height = (distanceSq - s_innerPart * radiusSq) * slope - s_pressDepth;
            }
            if (height != 0.0f) {
                Sand_MoveVertex(index, shiftX * Random_GetFloat() / SAND_SHIFT_SIZE,
                                height / SAND_LEVEL_HEIGHT, shiftZ * Random_GetFloat() / SAND_SHIFT_SIZE);
            }
        }
    }
}

/* Moves the sand under a foot towards a low level. */
void Sand_MakeLow(const sVec3 *position, f32 radius) {
    f32 radiusSq = radius * radius;
    f32 slope = -s_maxLevels / (radiusSq * (1.0f - s_innerPart));
    f32 shiftX;
    f32 shiftZ;
    int x;
    int z;
    u16 index;
    sSandVertex *vertex;
    sVec3Quad *copy;
    sVec3 delta;
    f32 distanceSq;
    int levels;

    if (!Sand_GetArea(&g_sandArea, position->x - radius, position->z - radius, position->x + radius,
                      position->z + radius)) {
        return;
    }
    shiftX = s_maxShift * (Random_GetFloat() * 2.0f - 1.0f);
    shiftZ = s_maxShift * (Random_GetFloat() * 2.0f - 1.0f);
    for (x = g_sandArea.firstX[0]; x < g_sandArea.lastX[0] + 1; x++) {
        for (z = g_sandArea.firstZ[0]; z < g_sandArea.lastZ[0] + 1; z++) {
            index = Sand_GetIndex(x, z);
            vertex = &g_sand.vertices[index];
            copy = &g_sand.shape.positions[vertex->positions[0]];
            Vec3_Subtract(&delta, &copy->xyz, position);
            distanceSq = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
            if (distanceSq < s_innerPart * radiusSq) {
                if (vertex->level < SAND_LOW_LEVEL) {
                    levels = MIN(s_maxLevels, SAND_LOW_LEVEL - vertex->level);
                } else {
                    levels = -MIN(s_maxLevels, vertex->level - SAND_LOW_LEVEL);
                }
            } else if (distanceSq > radiusSq) {
                levels = 0;
            } else if (vertex->level < SAND_LOW_LEVEL) {
                levels = (s_innerPart * radiusSq - distanceSq) * slope - s_maxLevels;
                levels = MIN(levels, SAND_LOW_LEVEL - vertex->level);
            } else {
                levels = (distanceSq - s_innerPart * radiusSq) * slope + s_maxLevels;
                levels = -MIN(levels, vertex->level - SAND_LOW_LEVEL);
            }
            if (levels != 0.0f) {
                Sand_MoveVertex(index, shiftX * Random_GetFloat() / SAND_SHIFT_SIZE, levels,
                                shiftZ * Random_GetFloat() / SAND_SHIFT_SIZE);
            }
        }
    }
}

// Nothing calls these two. In the prototype the first one still has a body
/* Does nothing in the retail game. (prototype name) */
void VB_Sand_AffectorSpInit(const sVec3 *position, f32 radius, f32 maxDepth, u32 isUp) {
}

/* Does nothing. (prototype name) */
void VB_Sand_AffectorSpHard(const sVec3 *position, const sVec3 *velocity, f32 radius) {
}
