/*
 * tmhandle.c  V2.1
 *
 * TMHandle managment routines
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "ToolManagerLib.h"

/* Set while InternalFreeTMHandle is deleting objects in the handler task. */
BOOL FreeingTMObjects=FALSE;

/* Allocate a TMHandle */
BOOL InternalAllocTMHandle(struct TMHandle *handle)
{
 int i;

 DEBUG_PRINTF("InternalAllocTMHandle(%08lx) called.\n",handle);

 /* Init list structures */
 for (i=0; i<TMOBJTYPES; i++) NewList(&handle->tmh_ObjectLists[i]);

 return(TRUE);
}

/* Free a TMHandle */
BOOL InternalFreeTMHandle(struct TMHandle *handle)
{
 int i;
 static const char *typenames[TMOBJTYPES]={
  "exec","image","sound","menu","icon","dock","access"
 };

 TMLogU("FreeTM: begin", (ULONG)handle);
 DEBUG_PRINTF("InternalFreeTMHandle(%08lx) called.\n",handle);

 /* Handler owns TimerPort: Prepare/StopImage use AbortIO+WaitIO so the
    timer device releases requests before CloseDevice on exit. */
 FreeingTMObjects=TRUE;
 TMLog("FreeTM: PrepareHandlerForTeardown");
 PrepareHandlerForTeardown(handle);
 TMLog("FreeTM: PrepareHandlerForTeardown done");

 /* Remove objects from lists */
 for (i=TMOBJTYPES-1; i>=0; i--) {
  /* Remove objects from one list */
  struct List    *tmol=&handle->tmh_ObjectLists[i];
  struct TMObject *tmobj;

  TMLog(typenames[i]);
  TMLog("FreeTM: deleting type list");
  /* Scan list and delete objects */
  while (tmobj=(struct TMObject *)GetHead(tmol)) {
   TMLogU("FreeTM: CallDeleteTMObject", (ULONG)tmobj);
   CallDeleteTMObject(tmobj);
   TMLog("FreeTM: CallDeleteTMObject returned");
  }
  TMLog("FreeTM: type list empty");
 }

 /* Do not ForceCloseWorkbench() here: CloseLibrary(workbench.library)
    immediately after RemoveAppWindow/AppMenu wedges the OS. Exit path
    closes it later from FreeResources() after a settle delay. Reload
    reuses the still-open WorkbenchBase (WBCount is already 0). */
 TMLog("FreeTM: DrainAppMsgPort");
 DrainAppMsgPort();
 FreeingTMObjects=FALSE;
 TMLog("FreeTM: done");
 DEBUG_PUTSTR("InternalFreeTMHandle done\n");

 return(TRUE);
}
