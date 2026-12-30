// plrun.c -- how a player runs to a place in a given time (the name of the unit is invented)

#include "common.h"
#include "game.h"
#include "libc.h"
#include "mat.h"
#include "player.h"
#include "plrun.h"
#include "vec.h"

#define SLOWEST_RUN         15.0f               // frames of an animation in a second
#define FASTEST_RUN         45.0f

static void PlayerRun_GetTurn(sPlayerRun *run, sVec2 *fromFacing, sVec2 *toFacing, u16 *turn);

/* Sets up a run between two places and two times, on the ground: also makes the y of the caller's `to` 0. The
   first PlayerRun_Update() replaces `from` by where the pose of the player is, and `fromFacing` by the way
   that his animation is turned. */
void PlayerRun_Start(sPlayerRun *run, sVec3 *from, sVec2 *fromFacing, u32 startTime, sVec3 *to,
                     sVec2 *toFacing, u32 endTime) {
    sVec3 way;

    run->startTime = startTime;
    run->endTime = endTime;
    run->flags = RUN_IS_NEW;
    Vec3_Copy(&run->from, from);
    Vec2_Copy(&run->fromFacing, fromFacing);
    Vec3_Copy(&run->to, to);
    Vec2_Copy(&run->toFacing, toFacing);
    run->lastTime = startTime;
    run->from.y = 0.0f;
    run->to.y = 0.0f;
    to->y = 0.0f;
    Vec3_Subtract(&way, from, to);                  // sic: nothing uses it
}

/* Works out where the player is, and the animation of the run. Returns its speed, in frames per second. */
f32 PlayerRun_Update(sPlayerRun *run, u32 time, sVec3 *position, sVec2 *facing, u32 *anim, sPlayer *player) {
    sSkelPose *pose = player->anim.pose;
    sVec3 way;

    if (run->flags & RUN_IS_NEW) {
        sVec3 looking;
        const sVec3 forward = { 0.0f, 0.0f, -1.0f };

        Vec3_MulMat(&looking, &forward, &player->anim.layers[0].rotation);
        run->fromFacing.x = looking.x;
        run->fromFacing.y = looking.z;
        run->from.x = pose->pos[0].x;
        run->from.z = pose->pos[0].z;
        run->flags &= ~RUN_IS_NEW;
    }
    if (time > run->endTime) {
        Vec3_Copy(position, &run->to);
        Vec2_Copy(facing, &run->toFacing);
        return 0.0f;
    } else if (time < run->startTime) {
        Vec3_Copy(position, &run->from);
        Vec2_Copy(facing, &run->fromFacing);
        return 0.0f;
    } else {
        sVec2 direction;
        u16 turn;
        u16 angle;
        f32 progress;
        f32 speed;
        f32 turnSpeed;
        f32 side;

        Vec3_Subtract(&way, &run->to, &run->from);
        progress = (f32)(int)(time - run->startTime) / (f32)(int)(run->endTime - run->startTime);
        way.y = 0.0f;
        if (Vec3_GetLength(&way) > 0.2f) {
            run->flags |= RUN_IS_LONG;
        } else {
            run->flags &= ~RUN_IS_LONG;
        }
        direction.x = way.x;
        direction.y = way.z;
        Vec2_NormalizeFast(&direction);
        speed = Vec3_GetLength(&way) * 1000.0f / (f32)(int)(run->endTime - run->startTime) * 15.0f;
        angle = Angle_FromCosine(Vec2_Dot(&run->toFacing, &direction));
        side = Vec2_Cross(&direction, &run->toFacing);
        *anim = VB_Plyr_FindDirectionAnim(side, angle) + (ANIM_SHUFFLE_BACK - ANIM_RUN_BACK);
        Vec3_ScaleBy(&way, progress);
        Vec3_Add(position, &run->from, &way);
        PlayerRun_GetTurn(run, &run->fromFacing, &run->toFacing, &turn);
        turnSpeed = (f32)turn / (f32)(int)(run->endTime - run->startTime) * 1.5f;
        if (speed < turnSpeed) {
            speed = turnSpeed;
        }
        turn = turn * progress;
        if (run->flags & RUN_TURNS_BACK) {
            turn = Angle_FromDegrees(360) - turn;
        }
        Vec2_Copy(facing, &run->fromFacing);
        Vec2_Rotate(facing, turn);
        if (speed > FASTEST_RUN) {
            speed = FASTEST_RUN;
        }
        if (speed < SLOWEST_RUN) {
            speed = SLOWEST_RUN;
        }
        return speed;
    }
}

/* The angle between two directions, and which way it goes. */
static void PlayerRun_GetTurn(sPlayerRun *run, sVec2 *fromFacing, sVec2 *toFacing, u16 *turn) {
    sVec2 from;
    sVec2 to;

    Vec2_Copy(&from, fromFacing);
    Vec2_Copy(&to, toFacing);
    Vec2_NormalizeFast(&from);
    Vec2_NormalizeFast(&to);
    *turn = Angle_FromCosine(Vec2_Dot(&from, &to));
    if (Vec2_Cross(&from, &to) > 0.0f) {
        run->flags |= RUN_TURNS_BACK;
    }
}
