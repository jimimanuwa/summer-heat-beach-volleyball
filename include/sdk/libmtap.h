// libmtap.h -- Sony multitap library (PsIIlibmtap 2.4)

#ifndef SDK_LIBMTAP_H
#define SDK_LIBMTAP_H

int sceMtapInit(void);
int sceMtapPortOpen(int port);
int sceMtapGetConnection(int port);

#endif
