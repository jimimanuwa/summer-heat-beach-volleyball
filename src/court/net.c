// net.c -- what the ball does to the cloth of the net
//
// Names are invented unless noted.

#include "ball.h"
#include "common.h"
#include "game.h"
#include "gstate.h"
#include "mat.h"
#include "replay.h"
#include "sway.h"
#include "vbpart.h"
#include "vec.h"

// What the ball is for the net: a sphere much larger than it, by its radius. The smaller one is for the
// replays in which the player moves the camera
#define NET_SPHERE_SCALE        8.0f
#define NET_SPHERE_SCALE_MANUAL 4.0f

#define NET_PUSH_TIME       30              // that the ball pushes it after they touch, in milliseconds
#define COS_45              0.707f

sVBSphere g_netBallSphere;                  // what the ball is for the net

/* Gives the net the ball that pushes it. */
void Net_SetBall(sVBParticleSystem *net) {
    sBall *ball = &g_balls[0];
    sVBSphere *sphere = &g_netBallSphere;

    Vec3_Copy(&sphere->center, &ball->position);
    sphere->radius = ball->rad * NET_SPHERE_SCALE;
    sphere->radiusSquared = sphere->radius * sphere->radius;
    net->numIterConstraint = 1;
    net->numSpheres = 1;
    net->spheres = sphere;
}

/* Puts the sphere of the ball where it pushes the net. It is so large that its side, and not its middle, has
   to be where the ball is: the middle goes to the side that the ball comes from. Nothing pushes the net when
   the ball is far from it or above it, or passes under it, nor outside a rally and what follows one. */
void Net_PushWithBall(sVBParticleSystem *net, u32 time) {
    sBall *ball = &g_balls[0];
    f32 maxHeight = 2.2f;                   // the top of the net
    int isFree = TRUE;
    f32 x;                                  // from the ball to the middle of the sphere: level, and halfway
    f32 y;                                  // up for a ball that goes over

    if ((g_game.flags & GAME_REPLAY) && (g_replays.flags & REPLAY_MANUAL)) {
        net->spheres[0].radius = ball->rad * NET_SPHERE_SCALE_MANUAL;
    } else {
        net->spheres[0].radius = ball->rad * NET_SPHERE_SCALE;
    }
    net->spheres[0].radiusSquared = net->spheres[0].radius * net->spheres[0].radius;
    if (ball->bPerformNetCollision) {
        maxHeight += 0.3f;
    }
    if (time <= ball->netColTime + NET_PUSH_TIME && time >= ball->netColTime) {
        f32 seconds = (time - ball->netColTime) * 0.001f;
        sVec3 way;

        Vec3_Scale(&way, &ball->netColVel, seconds * 0.6f);
        Vec3_Add(&net->spheres[0].center, &way, &ball->netColPos);
        if (Float_Abs(net->spheres[0].center.x) < net->spheres[0].radius - 0.1f) {
            isFree = FALSE;
        }
    }
    if (isFree) {
        Vec3_Copy(&net->spheres[0].center, &ball->position);
        if (Ball_IsOnFarSide(ball)) {
            ball->flags2 |= BALL2_NET_FROM_FAR_SIDE;
        } else {
            ball->flags2 &= ~BALL2_NET_FROM_FAR_SIDE;
        }
    }
    if (ball->hitResult < BALL_SAME_SIDE) {
        x = COS_45;
        y = COS_45;
    } else {
        x = 1.0f;
        y = 0.0f;
    }
    if (net->spheres[0].center.y > maxHeight || (ball->flags & BALL_UNDER_NET)) {
        net->numSpheres = 0;
    } else if (Float_Abs(ball->position.x) > ball->rad * 20.0f) {
        net->numSpheres = 0;
    } else {
        net->numSpheres = 1;
    }
    if (g_match.state != GSTATE_MATCH_RALLY && g_match.state != GSTATE_MATCH_POINT &&
        g_match.state != GSTATE_MATCH_DISPLAY_REPLAY && g_match.state != GSTATE_MATCH_POST_RALLY_REPLAY &&
        g_match.state != GSTATE_MATCH_REACT_TO_POINT && g_match.state != GSTATE_MATCH_UMPIRE &&
        g_match.state != GSTATE_MATCH_FINISHED_REPLAY && g_match.state != GSTATE_MATCH_FINISHED_RALLY) {
        net->numSpheres = 0;
    }
    if (ball->flags2 & BALL2_NET_FROM_FAR_SIDE) {
        net->spheres[0].center.x += x * (net->spheres[0].radius - ball->rad);
        net->spheres[0].center.y += y * (net->spheres[0].radius - ball->rad);
    } else {
        net->spheres[0].center.x -= x * (net->spheres[0].radius - ball->rad);
        net->spheres[0].center.y += y * (net->spheres[0].radius - ball->rad);
    }
}
