/*
 * workbench.c  V2.1
 *
 * open & close icon/workbench.library
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "ToolManagerLib.h"

/* Data */
static ULONG WBCount=0;
struct Library *WorkbenchBase=NULL;
BOOL WBUseOpenWorkbenchObject=FALSE;
BOOL WBHaveAppMenuTags=FALSE;   /* V44+: GetKey/UseKey/CommandKeyString */
BOOL WBHaveTitleKey=FALSE;     /* V45+: GetTitleKey for extra menu titles */

/* Try to open workbench.library. Prefer 45+ for OpenWorkbenchObjectA (reliable
 * launch); fall back to 37 for AddAppIcon/AddAppWindow etc. when on older OS. */
BOOL GetWorkbench(void)
{
 if (!WorkbenchBase) {
  WorkbenchBase=OpenLibrary("workbench.library",45);
  if (WorkbenchBase) {
   WBUseOpenWorkbenchObject=TRUE;  /* 45.39+ safe for OpenWorkbenchObjectA */
   if (WorkbenchBase->lib_Version>=45)
    WBHaveTitleKey=TRUE;           /* V45: new menu titles on strip */
   if (WorkbenchBase->lib_Version>=44)
    WBHaveAppMenuTags=TRUE;        /* V44: submenus, command key, separator */
  } else {
   WorkbenchBase=OpenLibrary("workbench.library",37);
   WBUseOpenWorkbenchObject=FALSE;
  }
 }
 if (WorkbenchBase) {
  WBCount++;
  DEBUG_PRINTF("WorkbenchBase 0x%08lx ",WorkbenchBase);
  DEBUG_PRINTF("(Count %2ld)\n",WBCount);
  DEBUG_PRINTF("OpenObject %s\n",WBUseOpenWorkbenchObject ? "yes" : "no");
  return(TRUE);
 }
 return(FALSE);
}

/* Try to close workbench.library */
void FreeWorkbench(void)
{
 DEBUG_PUTSTR("FreeWorkbench\n");

 if (WBCount>0) {
  WBCount--;
 }

 DEBUG_PRINTF("WBCount=%ld\n",WBCount);

 /* Do not CloseLibrary() while objects are still being torn down: Workbench
    may still be completing RemoveAppWindow and CloseLibrary can wedge the OS. */
 if (FreeingTMObjects || Closing) {
  return;
 }

 if (WBCount==0 && WorkbenchBase) {
  DEBUG_PUTSTR("CloseLibrary workbench\n");
  CloseLibrary(WorkbenchBase);
  WorkbenchBase=NULL;
  WBUseOpenWorkbenchObject=FALSE;
  WBHaveAppMenuTags=FALSE;
  WBHaveTitleKey=FALSE;
 }
}

/* Final release after AppWindow/AppMenu teardown.
   CloseLibrary(workbench.library) from the Handler task has frozen the OS
   on SAS/C builds once docks/CxObjs are gone. Clear our pointer only; do
   not CloseLibrary here. A leaked open count is preferable to a lockup. */
void ForceCloseWorkbench(void)
{
 DEBUG_PUTSTR("ForceCloseWorkbench\n");

 DrainAppMsgPort();

 WBCount=0;
 if (WorkbenchBase) {
  DEBUG_PUTSTR("ForceCloseWorkbench: skip CloseLibrary (exit wedge)\n");
  WorkbenchBase=NULL;
  WBUseOpenWorkbenchObject=FALSE;
  WBHaveAppMenuTags=FALSE;
  WBHaveTitleKey=FALSE;
 }
}
