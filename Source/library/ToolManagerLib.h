/*
 * ToolManagerLib.h  V2.1b
 *
 * shared library main include file
 *
 * (c) 1990-1996 Stefan Becker
 */

/* Compiler-independent register/saveds keywords (must be before any use) */
#include <clib/compiler-specific.h>

#ifndef __COMMODORE_DATE__
#define __COMMODORE_DATE__ __DATE__
#endif

/* System include files */
#include <exec/types.h>
#include <exec/libraries.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <dos/dostags.h>
#include <devices/timer.h>
#include <envoy/nipc.h>
#include <envoy/errors.h>
#include <graphics/gfxmacros.h>
#include <intuition/intuitionbase.h>
#include <libraries/iffparse.h>
#include <libraries/locale.h>
#include <libraries/screennotify.h>
#include <libraries/toolmanager.h>
#include <prefs/prefhdr.h>
#include <rexx/errors.h>
#include <workbench/workbench.h>
#include <workbench/icon.h>
#include <datatypes/datatypes.h>
#include <datatypes/pictureclass.h>
#include <datatypes/soundclass.h>
/* IDS_NORMAL/IDS_SELECTED for DrawIconStateA (intuition/imageclass.h or fallback) */
#ifndef IDS_NORMAL
#define IDS_NORMAL   0
#endif
#ifndef IDS_SELECTED
#define IDS_SELECTED 1
#endif

/* System function prototypes */
#include <proto/alib.h>
#include <proto/commodities.h>
#include <proto/diskfont.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/gadtools.h>
#include <proto/graphics.h>
#include <proto/icon.h>
#include <proto/iffparse.h>
#include <proto/intuition.h>
#include <proto/locale.h>
#include <proto/nipc.h>
#include <proto/rexxsyslib.h>
#include <proto/screennotify.h>
#include <proto/utility.h>
#include <proto/wb.h>
#include <proto/datatypes.h>

/* ANSI C include files */
#include <stdlib.h>
#include <string.h>

/* Compiler specific include files */
#include <lists.h>     /* GetHead() et al. */

/* Project specific include files */
#include "WBStart.h"
#define CATCOMP_NUMBERS
#define CATCOMP_STRINGS
#include "/locale/toolmanager.h"
#include "/ToolManagerPrefs.h"

/* Library <-> Handler IPC commands */
#define TMIPC_AllocTMHandle  0
#define TMIPC_FreeTMHandle   1
#define TMIPC_CreateTMObject 2
#define TMIPC_DeleteTMObject 3
#define TMIPC_ChangeTMObject 4

/* Image object activation commands */
#define IOC_DEACTIVE 1
#define IOC_ACTIVE   2
#define IOC_FULLANIM 3
#define IOC_CONTANIM 4

/* Menu IDs */
#define MENU_CLOSE 0
#define MENU_QUIT  1

/* Hook function prototype (plain types; caller passes args in a0/a1/a2) */
typedef ULONG (*HookFuncPtr)(struct Hook *, void *, void *);

/* Data structures */
struct TMHandle {
                 struct Message  tmh_Msg;      /* Library <-> Handler IPC */
                 UBYTE           tmh_Command;  /* Library <-> Handler IPC */
                 UBYTE           tmh_Type;     /* object type */
                 char           *tmh_Object;   /* object name */
                 struct TagItem *tmh_Tags;     /* object parameters */
                 struct List     tmh_ObjectLists[TMOBJTYPES];
                };

struct TMObject {
                 struct MinNode  tmo_Node;
                 struct List     tmo_Links;
                 char           *tmo_Name;
                 UBYTE           tmo_Type;
                 UBYTE           tmo_Pad;
                 /* will be extended different for each object type */
                };

struct TMLink {
               struct MinNode   tml_Node;
               ULONG            tml_Size;     /* size of structure */
               struct TMObject *tml_Linked;   /* linked object */
               struct TMObject *tml_LinkedTo; /* obj. is linked to this obj. */
               void            *tml_Active;   /* linked object is active */
               /* will be extended different for each object type */
              };

struct TMLinkImage { /* a link to an Image object */
                    struct TMLink    tmli_Link;
                    struct RastPort *tmli_RastPort; /* Draw images here */
                    UWORD            tmli_LeftEdge; /* (x,y) in RastPort */
                    UWORD            tmli_TopEdge;
                    UWORD            tmli_Width;    /* Image size */
                    UWORD            tmli_Height;
                    struct Image    *tmli_Normal;
                    struct Image    *tmli_Selected;
                   };

struct TMTimerReq {
                   struct timerequest  tmtr_Request;
                   struct TMLink      *tmtr_Link;
                  };

/* Library internal function prototypes */
/* config.c */
void ReadConfig(void);
void FreeConfig(void);

/* dockobj.c */
void ScreenCloseRequest(struct TMObject *, struct Screen *);
void ScreenOpenRequest(struct TMObject *, char *);
void HideAllDockWindows(void);
void ShowAllDockWindows(void);
BOOL DockVisibilityBusy(void);
BOOL AreDocksBrokerDisabled(void);
void SetDocksBrokerDisabled(BOOL);
void CloseDiskfontLibrary(void);
void HandleIDCMPEvents(void);

/* execobj.c */
BOOL CopyPathList(struct PathList **pla, struct PathList **plc,
                  struct PathList *oldpl);
void FreePathList(struct PathList *pla);

/* handler.c */
__SAVE_DS__ void HandlerEntry(void);

/* locale.c */
void GetLocale(void);
void FreeLocale(void);

/* objects.c */
BOOL InternalCreateTMObject(struct TMHandle *handle, char *object, ULONG type,
                            struct TagItem *tags);
BOOL CallDeleteTMObject(struct TMObject *tmobj);
BOOL InternalDeleteTMObject(struct TMHandle *handle, char *object);
BOOL InternalChangeTMObject(struct TMHandle *handle, char *object,
                            struct TagItem *tags);
struct TMObject *AllocateTMObject(ULONG size);
struct TMLink *AddLinkTMObject(struct TMHandle *handle, char *object,
                               ULONG type, struct TMObject *linkedto,
                               struct TagItem *tags);
void RemLinkTMObject(struct TMLink *tml);
void DeleteAllLinksTMObject(struct TMObject *tmobj);
void CallActivateTMObject(struct TMLink *tml, void *args);

/* readiff.c */
struct TMImageData *ReadIFFData(char *name);
void FreeIFFData(struct TMImageData *tmid);

/* rexx.c */
BOOL SendARexxCommand(char *command, ULONG len);

/* safety.c */
/* File logging (AmigaZen:Toolbox/ToolManager.log) is a development aid and
   is compiled out unless TM_LOGGING is defined (DEFINE=TM_LOGGING in
   SCOPTIONS). The arguments of TMLog()/TMLogU() must have no side effects. */
#ifdef TM_LOGGING
void TMLog(const char *);
void TMLogU(const char *, ULONG);
#else
#define TMLog(a)
#define TMLogU(a,b)
#endif
void SafeDeleteCxObjAll(struct CxObj *cxobj, struct TMLink *tml);
void SafeRemoveAppMenuItem(void *appmenu, struct TMLink *tml);
void SafeRemoveAppIcon(void *appicon, struct TMLink *tml);
void SafeRemoveAppWindow(void *appwin, struct TMLink *tml);
void DrainAppMsgPort(void);
void DrainBrokerPort(void);

/* tmhandle.c */
BOOL InternalAllocTMHandle(struct TMHandle *handle);
BOOL InternalFreeTMHandle(struct TMHandle *handle);

/* workbench.c */
BOOL GetWorkbench(void);
void FreeWorkbench(void);
void ForceCloseWorkbench(void);

/* imageobj.c: dock image timer helpers */
void DiscardPendingTimerIO(void);
void FinishTimerIO(struct IORequest *io);
void StopImageLinkForClose(struct TMLinkImage *);
void StopExecObjectTimers(struct TMHandle *handle);
void PrepareHandlerForTeardown(struct TMHandle *handle);
void DrainScreenNotifyPort(void);

/* System library base pointers */
extern struct Library *CxBase;
extern struct DosLibrary *DOSBase;
extern struct Library *GadToolsBase;
extern struct GfxBase *GfxBase;
extern struct Library *IFFParseBase;
extern struct IntuitionBase *IntuitionBase;
extern struct Library *NIPCBase;
extern struct Library *ScreenNotifyBase;
extern struct ExecBase *SysBase;
extern struct Library *UtilityBase;
extern struct Library *WorkbenchBase;
extern BOOL WBUseOpenWorkbenchObject;
extern BOOL WBHaveAppMenuTags;   /* V44+ AddAppMenuItemA tags */
extern BOOL WBHaveTitleKey;     /* V45+ WBAPPMENUA_GetTitleKey */

/* Global data */
extern const struct TagItem HandlerProcessTags[];
extern struct MsgPort *LibraryPort;
extern struct MsgPort *DummyPort;
extern struct MsgPort *IDCMPPort;
extern struct MsgPort *TimerPort;
extern struct MsgPort *AppMsgPort;
extern struct MsgPort *BrokerPort;
extern struct MsgPort *ScreenNotifyPort;
extern struct Entity  *LocalEntity;
extern struct timerequest *deftimereq;
extern struct TMHandle *PrivateTMHandle;
extern CxObj *Broker;
extern struct PathList *GlobalPath;
extern BOOL Closing;
extern BOOL FreeingTMObjects;
extern struct NewBroker BrokerData;
extern struct NewMenu DockMenu[];
extern char ToolManagerName[];
extern char PrefsFileName[TMPREFSPATHLEN];
void ResolvePrefsFileName(void);
BOOL EnsurePrefsDir(char *dirname);
extern char DefaultNoName[];
extern char DefaultDirName[];
extern char DefaultOutput[];
extern char DefaultPortName[];

/* Global defines */
#define TMVERSION     "2.2"
#define TMLIBREVISION 2
#define TMCRYEAR      "2026"

#ifdef DEBUG
__STDARGS__ void kputs(char *);
__STDARGS__ char kgetc(void);
__STDARGS__ void kprintf(char *,...);

#define DEBUG_PUTSTR(a) kputs(a);
#define DEBUG_GETCHR    kgetc();
#define DEBUG_PRINTF(a,b)  kprintf(a,b);
#else
#define DEBUG_PUTSTR(a)
#define DEBUG_GETCHR
#define DEBUG_PRINTF(a,b)
#endif
