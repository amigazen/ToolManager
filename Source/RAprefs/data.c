/*
 * data.c  V2.1
 *
 * configuration program global data
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "ToolManagerConf.h"

struct Library *WorkbenchBase=NULL;
struct Library *IconBase=NULL;
char *ProgramName;
UpdateWindowFuncPtr UpdateWindow=NULL;
HandleAppMsgFuncPtr HandleAppMsg=NULL;
struct Window *CurrentWindow;
FreeNodeFuncPtr FreeNodeFunctions[TMOBJTYPES]={FreeExecNode,
                                               FreeImageNode,
                                               FreeSoundNode,
                                               FreeMenuNode,
                                               FreeIconNode,
                                               FreeDockNode,
                                               FreeAccessNode};
struct List ObjectLists[TMOBJTYPES];
struct List PubScreenList;
struct RastPort TmpRastPort;
struct NewGadget NewGadget;
struct FileReqParms FileReqParms;
struct TextAttr ScreenTextAttr;
struct Screen *PublicScreen;
void *ScreenVI;
struct TextFont *ScreenFont;
struct MsgPort *IDCMPPort;
struct MsgPort *AppMsgPort=NULL;
/* When a GadTools sub-window (edit/select/listreq etc.) is open, main loop waits on its port and dispatches here */
struct MsgPort *SubWindowPort=NULL;
void *(*SubWindowHandler)(struct IntuiMessage *)=NULL;
/* Spare slot for an edit window port while a child window is open */
struct MsgPort *SavedSubWindowPort=NULL;
void *(*SavedSubWindowHandler)(struct IntuiMessage *)=NULL;
/* ReAction sub-window: object, event handler, close callback, and return value for UpdateWindow */
Object *SubWindowRAObject=NULL;
BOOL (*SubWindowRAHandler)(Object *, ULONG result, UWORD code)=NULL;
void (*SubWindowRACloseFunc)(void)=NULL;
void *SubWindowRAReturnData=NULL;
/* Parent ReAction sub-window saved while a GadTools child (dock tool list)
   is open, so UpdateDockEditWindow can restore it */
Object *SavedSubWindowRAObject=NULL;
BOOL (*SavedSubWindowRAHandler)(Object *, ULONG result, UWORD code)=NULL;
void (*SavedSubWindowRACloseFunc)(void)=NULL;
BOOL OSV39=FALSE;
BOOL WBScreen;
BOOL CreateIcons=TRUE;
UWORD WindowTop;
UWORD ListViewColumns=20;
UWORD ListViewRows=8;
UWORD WBXOffset=0;
UWORD WBYOffset=0;

/* Global gadget tags */
const struct TagItem DisabledTags[]={GA_Disabled, TRUE,
                                     TAG_DONE};

/* Preferences file names (resolved at startup; writes always use official). */
char PrefsFileName[TMPREFSPATHLEN]=TMPREFSUSE;
char SavePrefsFileName[TMPREFSPATHLEN]=TMPREFSSAVE;

/* TRUE if path exists (any object). */
static BOOL PrefsPathExists(char *name)
{
 BPTR lock;

 if (!name || !name[0]) {
  return(FALSE);
 }
 lock=Lock(name,ACCESS_READ);
 if (!lock) {
  return(FALSE);
 }
 UnLock(lock);
 return(TRUE);
}

/* Create ENV:ToolManager or ENVARC:ToolManager when missing. */
BOOL EnsurePrefsDir(char *dirname)
{
 BPTR lock;

 if (!dirname || !dirname[0]) {
  return(FALSE);
 }
 lock=Lock(dirname,ACCESS_READ);
 if (lock) {
  UnLock(lock);
  return(TRUE);
 }
 lock=CreateDir(dirname);
 if (!lock) {
  return(FALSE);
 }
 UnLock(lock);
 return(TRUE);
}

/* Prefer official paths; fall back to legacy flat ENV:/ENVARC: names. */
void ResolvePrefsPaths(void)
{
 if (PrefsPathExists(TMPREFSUSE)) {
  strcpy(PrefsFileName,TMPREFSUSE);
 } else if (PrefsPathExists(TMPREFSUSE_OLD)) {
  strcpy(PrefsFileName,TMPREFSUSE_OLD);
 } else {
  strcpy(PrefsFileName,TMPREFSUSE);
 }

 if (PrefsPathExists(TMPREFSSAVE)) {
  strcpy(SavePrefsFileName,TMPREFSSAVE);
 } else if (PrefsPathExists(TMPREFSSAVE_OLD)) {
  strcpy(SavePrefsFileName,TMPREFSSAVE_OLD);
 } else {
  strcpy(SavePrefsFileName,TMPREFSSAVE);
 }
}
