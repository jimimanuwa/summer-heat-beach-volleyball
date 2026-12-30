// oneshot.c -- plays a sound once, with the functions of snd.c

#include "common.h"
#include "snd.h"

/* Plays a sound once, and forgets it. Returns the number of the source, or -1 (invented name). */
int Snd_PlaySound(int bank, int sound) {
    int source = Snd_CreateSource(bank, sound);

    if (source != -1) {
        Snd_Play(source, 0);
        Snd_ReleaseSource(source, SND_RELEASE_WHEN_DONE);
    }
    return source;
}
