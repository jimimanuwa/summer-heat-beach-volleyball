// sifrpc.h -- remote calls to the I/O processor (Sony SDK names)

#ifndef SIFRPC_H
#define SIFRPC_H

#include "common.h"
#include "sdk/eekernel.h"

typedef void (*sceSifEndFunc)(void *);

typedef struct _sif_rpc_data {
    void *paddr;
    u32   pid;
    int   tid;
    u32   mode;
} sceSifRpcData;

typedef struct _sif_client_data {
    struct _sif_rpc_data    rpcd;
    u32                     command;
    void                   *buff;
    void                   *gp;
    sceSifEndFunc           func;
    void                   *para;
    struct _sif_serve_data *serve;      // set once the server has answered sceSifBindRpc
} sceSifClientData;

int sceSifBindRpc(sceSifClientData *client, u32 rpcNumber, u32 mode);
void sceSifInitRpc(u32 mode);
int sceSifCheckStatRpc(sceSifRpcData *data);
int sceSifCallRpc(sceSifClientData *client, u32 fno, u32 mode, void *send, int ssize,
                  void *receive, int rsize, sceSifEndFunc endFunc, void *endParam);

#endif
