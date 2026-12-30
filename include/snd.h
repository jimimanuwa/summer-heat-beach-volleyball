// snd.h -- sound effects and the streamed tracks

#ifndef SND_H
#define SND_H

#include "common.h"
#include "mat.h"
#include "vec.h"

// The EE side of the module in PS2VB.IRX, whose own functions have the same names with "IOP" in them:
// Snd_IOPInit, Snd_IOPCreateSource... Functions that only the EE has are marked as invented in snd.c.
//
// A source is one sound that plays, or waits to. Functions take its number, and refuse -1. Nearly all return
// -1 when the queue is full, and 0 when the command is in it.

// When Snd_ReleaseSource takes effect (invented names)
enum {
    SND_RELEASE_STOP,               // once the next update has told the IOP
    SND_RELEASE_NOW,
    SND_RELEASE_WHEN_DONE           // the sound plays to its end
};

// Sounds of the menus, in bank 0 (invented names)
enum {
    SND_MENU_BACK,
    SND_MENU_MOVE,
    SND_MENU_SELECT,
    SND_MENU_REFUSE                 // nothing to move to
};

typedef struct {
    sVec3 position;
    sVec3 velocity;
} sSnd3DProps;

void SndDoWork(void);
void Snd_Init(void);
void Snd_Term(void);
void Snd_ResetVols(void);
void SndUpdateBegin(void);
void Snd_Update(u8 wait);
int  Snd_IsReady(void);

int  Snd_LoadBank(u8 bank, u8 wait);
int  Snd_UnloadBank(u8 bank);
int  Snd_SetRoot(const char *path);
int  Snd_SetBaseStreamNum(int stream);
int  Snd_SetBankPrefix(const char *prefix);
int  Snd_UnloadFlaggedBanks(void);
int  Snd_FlagBank(u8 bank);

int  Snd_SetMasterSourceNum(int source, int master);
int  Snd_CreateMasterSource(void);
int  Snd_ReleaseMasterSource(int master);
int  Snd_SetMasterSourceProps(int master, const sSnd3DProps *props);

int  Snd_SetSoundList(int bank, int list, const s16 *sounds, int numSounds);
int  Snd_ClearSoundList(int list);
int  Snd_CreateSourceFromList(int list, int index);

// Snd_SetMode(): how a source with a place goes to the two speakers
#define SND_MODE_STEREO         0
#define SND_MODE_MONO           1               // the same on both
#define SND_MODE_SURROUND       2

int  Snd_SetNumListeners(u8 count);
int  Snd_SetListenerPos(int listener, const sVec3 *position);
int  Snd_SetListenerMat(int listener, const sMat33 *matrix);
int  Snd_SetListenerVel(int listener, const sVec3 *velocity);
int  Snd_SetListenerReverbLevel(int listener, int level);

int  Snd_CreateSource(u8 bank, int sound);
int  Snd_CreateTrackedSource(u8 bank, int sound, int *handle);
int  Snd_ReleaseSource(int source, u8 when);
int  Snd_QueueNextSource(int source, int next);
int  Snd_SetGroupPitch(int group, u8 pitch);
int  Snd_SetGroupVol(int group, int volume);
int  Snd_SetMode(u8 mode);                                      // SND_MODE_...
int  SndSetBankPriority(u8 numBanks, const u8 *banks);
int  Snd_Play(int source, u8 flags);
int  Snd_Stop(int source);
void Snd_StopAll(void);
int  SndRewind(int source);
int  Snd_Set3DProps(int source, const sSnd3DProps *props);
int  Snd_OverrideMaxDistance(int source, int distance);
int  Snd_SetSourceReverbLevel(int source, int level);
int  Snd_OverrideVol(int source, u8 volume);
int  Snd_OverridePan(int source, int pan);
int  Snd_SetPuttRate(int source, u8 rate, u32 silence);
int  Snd_OverrideFreq(int source, u32 frequency);
int  Snd_SetPitch(int source, int pitch);
int  Snd_PauseSource(int source);
int  Snd_UnpauseSource(int source);
int  Snd_PauseAll(void);
int  Snd_UnpauseAll(void);
int  Snd_PlaySound(int bank, int sound);        // returns the source, or -1

#endif
