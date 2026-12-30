// plrun.h -- how a player runs to a place in a given time (names are invented unless noted)

#ifndef PLRUN_H
#define PLRUN_H

#include "common.h"
#include "vec.h"

// sPlayerRun.flags
#define RUN_TURNS_BACK      0x01                // the turn goes the other way
#define RUN_IS_LONG         0x02                // more than 20 cm
#define RUN_IS_NEW          0x04                // the start is still to be read from the pose

struct sPlayer;

typedef struct {
    sVec3 from;
    sVec2 fromFacing;
    u32   startTime;
    sVec3 to;
    sVec2 toFacing;
    u32   endTime;
    u32   lastTime;                             // = startTime (prototype name)
    u8    flags;                                // RUN_...
} sPlayerRun;

// Should he be there by that time? (invented name)
static inline int PlayerRun_IsOver(const sPlayerRun *run, u32 time) {
    return run->endTime < time;
}

void PlayerRun_Start(sPlayerRun *run, sVec3 *from, sVec2 *fromFacing, u32 startTime, sVec3 *to,
                     sVec2 *toFacing, u32 endTime);
f32  PlayerRun_Update(sPlayerRun *run, u32 time, sVec3 *position, sVec2 *facing, u32 *anim,
                      struct sPlayer *player);

#endif
