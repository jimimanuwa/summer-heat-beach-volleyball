// replay.c -- the replays: the last seconds of the game, and the rallies that were kept
//
// Every state of the game is kept for a while. A clip has the first state of a rally and what the players did
// with their controllers from there on: to show it, the game plays it again.
//
// The names are invented, but for what replay.h says.

#include "cameras.h"
#include "common.h"
#include "fx.h"
#include "game.h"
#include "hud.h"
#include "libc.h"
#include "mem.h"
#include "picture.h"
#include "player.h"
#include "random.h"
#include "replay.h"
#include "res.h"
#include "script.h"
#include "sdk/sifdev.h"
#include "setup.h"

#define MIN_CLIP_LENGTH     10              // in steps
#define MIN_RALLY_LENGTH    240
#define MAX_INTEREST        9999999
#define TUTORIAL_INTEREST   10000
#define MANY_STATES         300
#define LAST_CAMERA         5               // of Replay_ChooseCamera(), counted from 0
#define BLINK_PERIOD        20              // in frames
#define BLINK_RED           15              // of them. In the others it is yellow

// The file with the demonstration of a tutorial. Replay_SaveTutorial() writes a sReplayPads for each step,
// not the four whole sControls that `pads` has room for
typedef struct {
    u32         length;
    sFrameInput controls;
    sControls   pads[REPLAY_STATES - 1][MAX_PLAYERS];
} sTutorialReplay;

u8 g_replayCamera = 0;                      // the next one for a replay

sReplays g_replays;

static void Replay_SaveState(sReplayState *state);
static void Replay_SaveTutorial(u32 tutorial);
static int  Replay_LoadTutorial(u32 tutorial);
static u32  Replay_FindRally(u32 length);
static void Replay_MakeClip(u32 clip, u32 length, u32 interest, u32 sound);

/* Clears g_replays and allocates its buffers. Each player has two more poses than REPLAY_POSES:
   REPLAY_POSE_LAST and REPLAY_POSE_NOW. */
void Replay_Init(void) {
    sReplays *replays = &g_replays;

    memset(replays, 0, sizeof(*replays));
    replays->states = Mem_Malloc(REPLAY_STATES * sizeof(sReplayState), "Replay State Frames");
    replays->pads = Mem_Malloc(REPLAY_PADS * sizeof(sReplayPads), "Replay Pad Data");
    replays->clips = Mem_Malloc(REPLAY_CLIPS * sizeof(sClip), "Replay Highlights Data");
    replays->poses = Mem_Malloc((REPLAY_POSES + 2) * MAX_PLAYERS * sizeof(sReplayPose),
                                "Replay Collision Data");
}

/* Forgets the clips. */
void Replay_ForgetClips(void) {
    int i;

    for (i = 0; i < REPLAY_CLIPS; i++) {
        g_replays.clips[i].interest = -1;
        g_replays.clips[i].time = -1;
    }
}

/* Does nothing. VB_Game_Update() calls it. */
void func_00169A18(void) {
}

/* The clip of least interest: the next one to be replaced. */
int Replay_GetWorstClip(void) {
    sReplays *replays = &g_replays;
    int least = MAX_INTEREST;
    int clip = 0;
    int i;

    for (i = 0; i < REPLAY_CLIPS; i++) {
        if (replays->clips[i].interest < least) {
            least = replays->clips[i].interest;
            clip = i;
        }
    }
    return clip;
}

/* The clip that comes next after a time, or the last one before it. -1 if there is none. */
int Replay_FindClip(int isAfter, int time) {
    sReplays *replays = &g_replays;
    int least = MAX_INTEREST;
    int clip = -1;
    int i;

    for (i = 0; i < REPLAY_CLIPS; i++) {
        int distance = replays->clips[i].time - time;

        if (!isAfter) {
            distance = -distance;
        }
        if (distance > 0 && distance < least) {
            if (replays->clips[i].interest >= 0) {
                least = distance;
                clip = i;
            }
        }
    }
    return clip;
}

/* Selects the camera of a replay: for a long one, the next of six, in turn; for a short one,
   CAMERA_DYNAMIC_2. BUG: it asks for the length of clip 0, whichever clip is shown. */
static void Replay_ChooseCamera(void) {
    if (g_replays.clips[0].length > MANY_STATES) {
        switch (g_replayCamera) {
        case 0:
            Cameras_Select(CAMERA_PLAYER_1);
            break;

        case 1:
            Cameras_Select(CAMERA_PLAYER_3);
            break;

        case 2:
            Cameras_Select(CAMERA_DYNAMIC_1);
            break;

        case 3:
            Cameras_Select(CAMERA_UMPIRE);
            break;

        case 4:
            Cameras_Select(CAMERA_CORNER_1);
            break;

        default:
            Cameras_Select(CAMERA_CORNER_4);
            break;
        }
        g_replayCamera = g_replayCamera < LAST_CAMERA ? g_replayCamera + 1 : 0;
    } else {
        Cameras_Select(CAMERA_DYNAMIC_2);
    }
}

/* Copies the players, the level, the umpire, the ball and `superSpike` of g_setup to a clip. */
static void Clip_SaveSetup(u32 clip) {
    sClipSetup *kept = &g_replays.clips[clip].setup;
    sSetup *setup = &g_setup;

    memcpy(kept->players, setup->players, sizeof(kept->players));
    kept->levelArchive = setup->levelArchive;
    kept->umpire = setup->umpire;
    kept->ball = setup->ball;
    kept->superSpike = setup->superSpike;
}

/* Copies the players, the level, the umpire, the ball and `superSpike` of a clip to g_setup. Nothing is
   loaded here. */
static void Clip_RestoreSetup(u32 clip) {
    sClipSetup *kept = &g_replays.clips[clip].setup;
    sSetup *setup = &g_setup;

    memcpy(setup->players, kept->players, sizeof(setup->players));
    setup->levelArchive = kept->levelArchive;
    setup->umpire = kept->umpire;
    setup->ball = kept->ball;
    setup->superSpike = kept->superSpike;
}

/* The length of a clip. */
u32 Clip_GetLength(u32 clip) {
    sReplays *replays = &g_replays;

    return replays->clips[clip].length;
}

/* Had the ball hit nothing, or only the court, in the step of so many states ago? 0 is the last one. */
#define REPLAY_IS_RALLY_START(states, nextState, ago) \
    (((const sBall *)(states)[((nextState) + REPLAY_STATES - 1 - (ago)) % REPLAY_STATES].ball) \
         ->thisFramesCollisions < 2)

/* How many of the last states, `length` at most, make a clip of the rally: from five in a row in which the
   ball hit nothing, or only the court. */
static u32 Replay_FindRally(u32 length) {
    sReplays *replays = &g_replays;
    sReplayState *states = replays->states;
    u32 count = replays->nextState;

    if (replays->flags & REPLAY_STATES_FULL) {
        count = REPLAY_STATES - 1;
    }
    if (length < count) {
        count = length;
    }
    if (count < MIN_CLIP_LENGTH) {
        return 0;
    }
    count--;
    while (!(REPLAY_IS_RALLY_START(states, replays->nextState, count)
             && REPLAY_IS_RALLY_START(states, replays->nextState, count - 1)
             && REPLAY_IS_RALLY_START(states, replays->nextState, count - 2)
             && REPLAY_IS_RALLY_START(states, replays->nextState, count - 3)
             && REPLAY_IS_RALLY_START(states, replays->nextState, count - 4))
           && count > MIN_CLIP_LENGTH) {
        count--;
    }
    return count;
}

/* Shows the next clip, or ends the replay. */
void Replay_EndClip(int isNext) {
    sReplays *replays = &g_replays;

    if (!isNext) {
        g_match.bReplayToPlay = FALSE;
    } else {
        int clip = Replay_FindClip(TRUE, replays->clips[replays->clip].time);

        if (clip >= 0) {
            replays->clip = clip;
            replays->flags &= ~REPLAY_MANUAL;
            replays->frame = 0;
            replays->nextFrame = 0;
            replays->numRecorded = 0;
            replays->nextPads = 0;
            replays->nextState = 0;
            replays->nextPose = 0;
            replays->flags &= ~REPLAY_STATES_FULL;
            Replay_ChooseCamera();
            Replay_PlayFrame(0);
        } else {
            g_match.bReplayToPlay = FALSE;
        }
    }
    Ball_ResetTrails(&g_balls[0]);
}

/* Keeps the rally that has ended, its last `length` states at most, as a clip in the place of the one of
   least interest. `rallyLength` is its interest. Returns -1 if it keeps nothing: on the ice court, or with
   less than MIN_RALLY_LENGTH states, except in a tutorial. In the second case g_replays.clip has changed all
   the same. */
int Replay_KeepRally(u32 length, u32 rallyLength, u32 sound) {
    sReplays *replays = &g_replays;
    u32 available;

    if (g_game.subGame == SUB_GAME_MATCH) {
        return -1;
    }
    replays->clip = Replay_GetWorstClip();
    available = Replay_FindRally(MIN(length, REPLAY_STATES));
    if (!SubGame_IsTutorial(g_game.subGame) && available < MIN_RALLY_LENGTH) {
        return -1;
    }
    Replay_MakeClip(replays->clip, available, rallyLength, sound);
    return 0;
}

/* Puts the game in a state that was kept, and moves every time in it to the present. Its ball in play
   becomes the first one. */
static void Replay_RestoreState(sReplayState *state) {
    sPlayer *players = g_players;
    sBall *ball = &g_balls[0];
    sTeam *teams = g_teams;
    sServe *serve = &g_serve;
    sVBPlyrHit *hits = gVBPlyrHit;
    sVBPlyrSpike *spikes = gVBPlyrSpike;
    sScript *script = &g_sceneScript;
    sMatchLevels *levels = &g_match.levels;
    int delta;
    u32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        memcpy(&players[i], state->players[i].player, sizeof(state->players[i].player));
        memcpy(&players[i].anim, state->players[i].anim, sizeof(state->players[i].anim));
    }
    memcpy(ball, state->ball, sizeof(state->ball));
    memcpy(teams, state->teams, sizeof(state->teams));
    memcpy(serve, &state->serve, sizeof(state->serve));
    memcpy(hits, state->hits, sizeof(state->hits));
    memcpy(spikes, state->spikes, sizeof(state->spikes));
    memcpy(script, &state->script, sizeof(state->script));
    memcpy(levels, &state->matchLevels, sizeof(state->matchLevels));
    memcpy(&gUmpire.anim, state->umpire, sizeof(state->umpire));
    Random_SetMatchSeed(state->matchRandomSeed);
    g_game.aiSkill = state->aiSkill;
    g_game.stepCount = state->stepCount;
    delta = g_game.nextSetTime - state->time;
    g_replays.clips[g_replays.clip].eventTime += delta;
    ball->lastTime += delta;
    ball->launchTime += delta;
    ball->landingTime += delta;
    ball->netColTime += delta;
    serve->gauge.startTime += delta;
    serve->gauge.endTime += delta;
    serve->rallyTime += delta;
    serve->chooseTime += delta;
    for (i = 0; i < MAX_PLAYERS; i++) {
        sPlayer *player = &players[i];

        player->setTime += delta;
        player->body.time += delta;
        player->netTime += delta;
        player->anim.layers[0].state.startTime += delta;
        player->anim.layers[0].state.endTime += delta;
        player->anim.layers[0].state.blendStartTime += delta;
        player->anim.layers[0].state.blendEndTime += delta;
        player->anim.layers[1].state.startTime += delta;
        player->anim.layers[1].state.endTime += delta;
        player->anim.layers[1].state.blendStartTime += delta;
        player->anim.layers[1].state.blendEndTime += delta;
        player->anim.limb.state.startTime += delta;
        player->anim.limb.state.endTime += delta;
        player->anim.limb.state.blendStartTime += delta;
        player->anim.limb.state.blendEndTime += delta;
        player->anim.limb.fadeStartTime += delta;
        player->anim.limb.fadeEndTime += delta;
        hits[i].startHitTime += delta;
        hits[i].predictedHitTime += delta;
        hits[i].initialPressTime += delta;
        hits[i].initialReleaseTime += delta;
        hits[i].run.startTime += delta;
        hits[i].run.endTime += delta;
        hits[i].run.lastTime += delta;
        hits[i].hitGroundTime += delta;
    }
    gUmpire.anim.layers[0].state.startTime += delta;
    gUmpire.anim.layers[0].state.endTime += delta;
    gUmpire.anim.layers[0].state.blendStartTime += delta;
    gUmpire.anim.layers[0].state.blendEndTime += delta;
    gUmpire.anim.layers[1].state.startTime += delta;
    gUmpire.anim.layers[1].state.endTime += delta;
    gUmpire.anim.layers[1].state.blendStartTime += delta;
    gUmpire.anim.layers[1].state.blendEndTime += delta;
}

/* Are there at least REPLAY_STATES - 1 states? Nothing uses it. */
static int Replay_HasManyStates(void) {
    sReplays *replays = &g_replays;

    if (!(replays->flags & REPLAY_STATES_FULL) && replays->nextState < REPLAY_STATES - 1) {
        return FALSE;
    }
    return TRUE;
}

/* Forgets what was recorded and how far the replay is, with every flag. The memory stays, and the clips. */
void Replay_Reset(void) {
    sReplays *replays = &g_replays;

    memset(replays, 0, offsetof(sReplays, states));
}

/* Keeps the last `length` states as a clip. */
static void Replay_MakeClip(u32 clip, u32 length, u32 interest, u32 sound) {
    sReplays *replays = &g_replays;
    sReplayState *states = replays->states;
    sReplayPads *pads = replays->pads;
    sClip *clips = replays->clips;
    u32 firstState;
    u32 firstPads;

    Clip_SaveSetup(clip);
    clips[clip].length = length;
    clips[clip].interest = interest;
    clips[clip].sound = sound;
    clips[clip].time = g_game.time - g_match.startTime;
    if (Random_GetFloat() > 0.6f) {
        clips[clip].speed = 0.5f;
    } else {
        clips[clip].speed = 1.0f;
    }
    firstState = (replays->nextState + REPLAY_STATES - clips[clip].length) % REPLAY_STATES;
    firstPads = (replays->nextPads + REPLAY_PADS - clips[clip].length) % REPLAY_PADS;
    clips[clip].state = states[firstState];
    if (firstPads + clips[clip].length > REPLAY_PADS) {
        u32 count = REPLAY_PADS - firstPads;
        u32 rest = clips[clip].length - count;

        memcpy(clips[clip].pads, &pads[firstPads], count * sizeof(sReplayPads));
        memcpy(&clips[clip].pads[count], pads, rest * sizeof(sReplayPads));
    } else {
        memcpy(clips[clip].pads, &pads[firstPads], clips[clip].length * sizeof(sReplayPads));
    }
    replays->curOff = 0;
    replays->nextPads = 0;
    replays->nextState = 0;
    replays->nextPose = 0;
    replays->flags &= ~REPLAY_STATES_FULL;
}

/* Writes the game as it is now to a state. Of the players, their animations, the ball in play and the umpire
   it keeps only the first words of each struct; the other balls are left out. */
static void Replay_SaveState(sReplayState *state) {
    sPlayer *players = g_players;
    sBall *ball = &g_balls[g_ballInPlay];
    sServe *serve = &g_serve;
    sTeam *teams = g_teams;
    sVBPlyrHit *hits = gVBPlyrHit;
    sVBPlyrSpike *spikes = gVBPlyrSpike;
    sScript *script = &g_sceneScript;
    sFrameInput *controls = &gStepInput;
    sMatchLevels *levels = &g_match.levels;
    u32 i;

    state->stepCount = g_game.stepCount;
    state->time = g_game.nextSetTime;
    state->aiSkill = g_game.aiSkill;
    state->matchRandomSeed = Random_GetMatchSeed();
    for (i = 0; i < MAX_PLAYERS; i++) {
        memcpy(state->players[i].player, &players[i], sizeof(state->players[i].player));
        memcpy(state->players[i].anim, &players[i].anim, sizeof(state->players[i].anim));
    }
    memcpy(state->ball, ball, sizeof(state->ball));
    memcpy(state->teams, teams, sizeof(state->teams));
    memcpy(&state->serve, serve, sizeof(state->serve));
    memcpy(state->hits, hits, sizeof(state->hits));
    memcpy(state->spikes, spikes, sizeof(state->spikes));
    memcpy(&state->script, script, sizeof(state->script));
    memcpy(&state->controls, controls, sizeof(state->controls));
    memcpy(&state->matchLevels, levels, sizeof(state->matchLevels));
    memcpy(state->umpire, &gUmpire.anim, sizeof(state->umpire));
}

/* Keeps one step of the game: its state, the controllers, and the poses of the players, for the collisions.
   Of the poses there are only the present ones, those of the last step, and those of the one or two steps
   before the ball touched a player. The recording of a demonstration (REPLAY_RECORDS_TUTORIAL) ends here
   when the states are full. */
void Replay_Record(void) {
    sReplays *replays = &g_replays;
    sReplayState *state = replays->states;
    sReplayPads *pads = replays->pads;
    sReplayPose *poses = replays->poses;
    sFrameInput *controls = &gStepInput;
    sReplayState *last = &state[(replays->nextState + REPLAY_STATES - 1) % REPLAY_STATES];
    sReplayState *lastButOne = &state[(replays->nextState + REPLAY_STATES - 2) % REPLAY_STATES];
    u32 nextState;
    u32 nextPads;
    u32 i;

    state += replays->nextState;
    pads += replays->nextPads;
    if ((g_balls[g_ballInPlay].thisFramesCollisions & (1 << BALL_HIT_PLAYER))
        || (g_balls[g_ballInPlay].lastFramesCollisions & (1 << BALL_HIT_PLAYER))) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            memcpy(&poses[replays->nextPose * MAX_PLAYERS + i], &poses[REPLAY_POSE_LAST * MAX_PLAYERS + i],
                   sizeof(sReplayPose));
            lastButOne->players[i].player[REPLAY_PLAYER_POSE] = replays->nextPose;
        }
        replays->nextPose++;
        replays->nextPose %= REPLAY_POSES;
    } else {
        for (i = 0; i < MAX_PLAYERS; i++) {
            lastButOne->players[i].player[REPLAY_PLAYER_POSE] = -1;
        }
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        memcpy(&poses[REPLAY_POSE_LAST * MAX_PLAYERS + i], &poses[REPLAY_POSE_NOW * MAX_PLAYERS + i],
               sizeof(sReplayPose));
        last->players[i].player[REPLAY_PLAYER_POSE] = REPLAY_POSE_LAST;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        memcpy(&poses[REPLAY_POSE_NOW * MAX_PLAYERS + i], &g_players[i].body.spheres, sizeof(sReplayPose));
        g_players[i].replayPose = REPLAY_POSE_NOW;
    }
    Replay_SaveState(state);
    for (i = 0; i < MAX_PLAYERS; i++) {
        memcpy(&pads->pads[i], &controls->pad[i], sizeof(pads->pads[i]));
    }
    nextState = ++replays->nextState;
    nextPads = ++replays->nextPads;
    replays->nextState %= REPLAY_STATES;
    replays->nextPads %= REPLAY_PADS;
    if (nextState != replays->nextState) {
        replays->flags |= REPLAY_STATES_FULL;
    }
    if (nextPads != replays->nextPads) {
        replays->flags |= REPLAY_PADS_FULL;
    }
    if (Replay_IsRecording(replays)) {
        if (replays->flags & REPLAY_STATES_FULL) {
            replays->nextState = REPLAY_STATES;
            Replay_StopRecording(VB_Game_GetSubGame());
            replays->nextState = 0;
        }
    }
}

/* Plays one step of the clip. Is it over? */
int Replay_PlayFrame(u32 frame) {
    sReplays *replays = &g_replays;
    sFrameInput *controls = &gStepInput;
    sClip *clips = replays->clips;
    sReplayState *state;
    sFrameInput played;
    u32 i;
    int clipIndex = replays->clip;
    u32 length = clips[clipIndex].length;

    if (clips[clipIndex].interest < 0) {
        return TRUE;
    }
    if (frame == replays->nextFrame) {
        if (frame >= length) {
            return TRUE;
        }
        if (!gbVisualsOnly) {
            replays->nextFrame = frame + 1;
        }
        frame %= length;
        if (frame == 0) {
            state = &clips[clipIndex].state;
            if (!(g_game.flags & GAME_SUB_GAME)) {
                Replay_RestoreState(state);
            }
            memcpy(&played, &clips[clipIndex].state.controls, sizeof(played));
        }
        for (i = 0; i < MAX_PLAYERS; i++) {
            memcpy(&played.pad[i], &clips[clipIndex].pads[frame].pads[i], sizeof(sReplayPad));
        }
        memcpy(controls, &played, sizeof(played));
        if (g_replays.nextFrame > g_replays.numRecorded) {
            Replay_Record();
            g_replays.numRecorded = g_replays.nextFrame;
        }
    } else if (frame < replays->nextFrame) {
        sReplayState *states = replays->states;

        state = &states[(replays->nextState + REPLAY_STATES + frame - replays->numRecorded) % REPLAY_STATES];
        Replay_RestoreState(state);
        memcpy(&played, &state->controls, sizeof(played));
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (state->players[i].player[REPLAY_PLAYER_POSE] >= 0) {
                sReplayPose *poses = replays->poses;

                memcpy(&g_players[i].body.spheres,
                       &poses[state->players[i].player[REPLAY_PLAYER_POSE] * MAX_PLAYERS + i],
                       sizeof(sReplayPose));
            }
        }
        for (i = 0; i < MAX_PLAYERS; i++) {
            memcpy(&played.pad[i], &clips[clipIndex].pads[frame].pads[i], sizeof(sReplayPad));
        }
        memcpy(controls, &played, sizeof(played));
        g_replays.nextFrame = frame + 1;
    }
    return FALSE;
}

/* Writes the clips to a file of the PC. Nothing uses it. */
static void Clip_SaveFile(u32 number) {
    sReplays *replays = &g_replays;
    sClip *clips = replays->clips;
    char name[256];
    int file;

    sprintf(name, "host0:\\bvb\\replays\\REP%02d.dat", number);
    file = sceOpen(name, SCE_WRONLY | SCE_CREAT | SCE_TRUNC);
    if (file < 0) {
        printf("\nCould not open %s for writing", name);
        return;
    }
    sceWrite(file, clips, REPLAY_CLIPS * sizeof(sClip));
    sceClose(file);
}

/* Reads all the clips from a file of the PC, and takes the settings of the game from the first one. FALSE if
   there is no such file: then nothing changes. */
int Clip_LoadFile(u32 number) {
    sReplays *replays = &g_replays;
    sClip *clips = replays->clips;
    char name[30];
    int file;

    sprintf(name, "host0:\\bvb\\replays\\REP%02d.dat", number);
    file = sceOpen(name, SCE_RDONLY);
    if (file < 0) {
        return FALSE;
    }
    Replay_ForgetClips();
    sceLseek(file, 0, SCE_SEEK_SET);
    sceRead(file, clips, REPLAY_CLIPS * sizeof(sClip));
    sceClose(file);
    Clip_RestoreSetup(0);
    return TRUE;
}

/* Colors PICTURE_REWIND and PICTURE_FORWARD while the triggers move a replay: dark grey, and with no alpha if
   the clip has no more frames on that side. The one of the way that the time goes now blinks, red and yellow.
   Also shows HUD_CAMERA. */
void Replay_UpdateHud(int framesBefore, int framesAfter) {
    static u32 blinkTime = 0;
    int isRed = blinkTime++ % BLINK_PERIOD < BLINK_RED;

    if ((g_game.flags & GAME_REPLAY) && (g_replays.flags & REPLAY_MANUAL)) {
        Script_StartReplay(NULL);
        if (framesBefore > 1) {
            Quad_SetColorBytes(&g_pictures[PICTURE_REWIND].quad, 128, 64, 64, 64);
        } else {
            Quad_SetColorBytes(&g_pictures[PICTURE_REWIND].quad, 0, 0, 0, 0);
        }
        if (framesAfter > 1) {
            Quad_SetColorBytes(&g_pictures[PICTURE_FORWARD].quad, 128, 64, 64, 64);
        } else {
            Quad_SetColorBytes(&g_pictures[PICTURE_FORWARD].quad, 0, 0, 0, 0);
        }
        if (Float_Abs(g_game.timeScale) >= 0.05f) {
            int picture = PICTURE_FORWARD;

            if (g_game.timeScale < 0.0f) {
                picture = PICTURE_REWIND;
            }
            if (isRed) {
                Quad_SetColorBytes(&g_pictures[picture].quad, 255, 255, 0, 0);
            } else {
                Quad_SetColorBytes(&g_pictures[picture].quad, 128, 255, 255, 0);
            }
        }
        Hud_Show(HUD_CAMERA);
    }
}

/* Goes to the start of the clip and changes the display and the camera for a replay; with GAME_SUB_GAME,
   those two stay as they are. Always TRUE. */
static int Replay_Start(void) {
    sReplays *replays = &g_replays;

    VB_Plyr_SignalTeleport(NULL);
    g_game.flags |= GAME_REPLAY;
    replays->flags &= ~REPLAY_MANUAL;
    replays->frame = 0;
    replays->nextFrame = 0;
    replays->numRecorded = 0;
    if (g_game.flags & GAME_SUB_GAME) {
        return TRUE;
    }
    Hud_Hide(HUD_NAMES);
    VB_Hud_SetReplayMode(REPLAY_MODE_NORMAL);
    Hud_Show(HUD_REPLAY);
    Replay_ChooseCamera();
    return TRUE;
}

/* Ends the replay. */
void Replay_Stop(void) {
    sReplays *replays = &g_replays;

    g_game.flags &= ~GAME_REPLAY;
    Hud_Hide(HUD_REPLAY);
    replays->nextPads = 0;
    replays->nextState = 0;
    replays->nextPose = 0;
    replays->flags &= ~REPLAY_STATES_FULL;
    Script_StartReplay(NULL);
}

/* Starts a replay: of one clip, or of every one after it. */
void Replay_Show(int isEveryClip) {
    if (isEveryClip) {
        g_game.flags |= GAME_HIGHLIGHTS;
    } else {
        g_game.flags &= ~GAME_HIGHLIGHTS;
    }
    Replay_Start();
    g_match.bPlayingReplayRally = TRUE;
    g_match.bPlayingRally = FALSE;
    Fx_Set(FX_REPLAY);
    VB_Plyr_SetLOD(&g_players[0], SKIN_BY_DISTANCE);
    VB_Plyr_SetLOD(&g_players[1], SKIN_BY_DISTANCE);
    VB_Plyr_SetLOD(&g_players[2], SKIN_BY_DISTANCE);
    VB_Plyr_SetLOD(&g_players[3], SKIN_BY_DISTANCE);
    VB_FXPlyrReset(&g_players[0], g_game.time);
    VB_FXPlyrReset(&g_players[1], g_game.time);
    VB_FXPlyrReset(&g_players[2], g_game.time);
    VB_FXPlyrReset(&g_players[3], g_game.time);
    VB_FXBallReset(MAX_BALLS, g_game.time);
    Ball_ResetTrails(&g_balls[0]);
}

/* Starts to record the demonstration of a tutorial. */
void Replay_StartRecording(void) {
    sReplays *replays = &g_replays;

    replays->curOff = 0;
    replays->nextPads = 0;
    replays->nextState = 0;
    replays->nextPose = 0;
    replays->flags &= ~REPLAY_STATES_FULL;
    replays->clip = 0;
    Replay_SetRecording(replays);
}

/* Ends the recording of the demonstration of a tutorial, if there is one, and writes it to a file of the
   PC. */
void Replay_StopRecording(u32 tutorial) {
    sReplays *replays = &g_replays;

    if (!Replay_IsRecording(replays)) {
        return;
    }
    Replay_KeepRally(replays->nextState, 0, 0);
    Replay_SaveTutorial(tutorial);
    Replay_ClearRecording(replays);
}

/* Shows the demonstration of a tutorial. */
void Replay_ShowTutorial(u32 tutorial) {
    if (!Replay_LoadTutorial(tutorial)) {
        return;
    }
    g_game.flags &= ~GAME_HIGHLIGHTS;
    Replay_Start();
    g_match.bPlayingReplayRally = TRUE;
    g_match.bPlayingRally = FALSE;
    g_match.bReplayToPlay = TRUE;
}

/* Writes the first clip to a file of the PC, as a sTutorialReplay. Replay_KeepRally() may have put the
   demonstration in another one. */
static void Replay_SaveTutorial(u32 tutorial) {
    sReplays *replays = &g_replays;
    sClip *clips = replays->clips;
    char name[256];
    int file;

    sprintf(name, "host0:\\bvb\\tutsave\\TUT%02d.dat", tutorial);
    file = sceOpen(name, SCE_WRONLY | SCE_CREAT | SCE_TRUNC);
    if (file < 0) {
        printf("\nCould not open %s for writing", name);
        return;
    }
    sceWrite(file, &clips->length, sizeof(clips->length));
    sceWrite(file, &clips->state.controls, sizeof(clips->state.controls));
    sceWrite(file, clips->pads, clips->length * sizeof(sReplayPads));
    sceClose(file);
}

/* Nothing uses it. Bug: not all the controllers are copied. */
static int Replay_LoadTutorialFromHost(u32 tutorial) {
    sReplays *replays = &g_replays;
    sClip *clips = replays->clips;
    char name[30];
    int file;
    sTutorialReplay buffer;
    sTutorialReplay *data = &buffer;

    sprintf(name, "host0:\\bvb\\tutload\\TUT%02d.dat", tutorial);
    file = sceOpen(name, SCE_RDONLY);
    if (file < 0) {
        return FALSE;
    }
    sceLseek(file, 0, SCE_SEEK_SET);
    sceRead(file, data, sizeof(buffer));
    replays->clip = 0;
    replays->clips->length = data->length;
    memcpy(replays->clips->pads, data->pads, clips->length * sizeof(sReplayPads));
    memcpy(&replays->clips->state.controls, &data->controls, sizeof(sReplayPads));
    sceClose(file);
    return TRUE;
}

/* Puts the demonstration of a tutorial, from its file, in the first clip, and that one will be shown. Always
   TRUE. Bug: not all the controllers are copied. */
static int Replay_LoadTutorial(u32 tutorial) {
    void *phys;
    sReplays *replays = &g_replays;
    sClip *clips = replays->clips;
    char name[30];
    sTutorialReplay *data;

    sprintf(name, "TUT%02d.dat", tutorial);
    data = Res_Load(name, NULL, 0, &phys, "Tutorial data");
    replays->clip = 0;
    clips->length = data->length;
    memcpy(clips->pads, data->pads, clips->length * sizeof(sReplayPads));
    memcpy(&clips->state.controls, &data->controls, sizeof(sReplayPads));
    clips->interest = TUTORIAL_INTEREST;
    return TRUE;
}

/* A demonstration that was recorded at 60 frames per second, for 50: one of six steps is left out. Nothing
   uses it. */
static void Replay_SetTutorial(sReplays *replays, sTutorialReplay *data) {
    u32 numGroups = data->length / 6;
    u32 rest = data->length % 6;
    int first = g_game.subGame == SUB_GAME_TUT_BLOCK;
    sReplayPads *from = (sReplayPads *)data->pads;
    sClip *clips = replays->clips;
    sReplayPads *to = clips->pads;
    u32 i;

    clips->length = 0;
    for (i = 0; i < numGroups; i++) {
        memcpy(to, &from[first], 5 * sizeof(sReplayPads));
        to += 5;
        from += 6;
        clips->length += 5;
    }
    clips->length += rest;
}
