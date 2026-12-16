/*
 * movewindow.c  V2.1
 *
 * move window handling
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "ToolManagerConf.h"

/* Window data */
struct Window *MoveWindowPtr=NULL; /* Window */
static UWORD ww,wh;                /* Window size */
static BOOL MoveWinBusy=FALSE;
static struct MsgPort *MovePort=NULL;

/* Gadget data */
static struct IntuiText it={1,0,JAM2,INTERWIDTH,INTERHEIGHT/2,NULL,NULL,NULL};
static struct Gadget g={NULL,0,0,0,0,GFLG_GADGHNONE|GFLG_LABELITEXT,
                        GACT_IMMEDIATE,GTYP_SYSGADGET|GTYP_WDRAGGING,NULL,NULL,
                        &it,0,NULL,0,NULL};
static struct Window *GadWindow;
static struct Gadget *XGad,*YGad;
static ULONG OldX,OldY;
ULONG MoveWindowOffX,MoveWindowOffY;

/* Deferred open/close so CloseWindowSafely(Forbid) never runs while the
   triggering IDCMP message is still unreplied (see main.c). */
#define MOVECMD_NONE  0
#define MOVECMD_CLOSE 1
#define MOVECMD_OPEN  2
static ULONG DeferredMoveCmd=MOVECMD_NONE;
static struct Window *DeferredGadWin=NULL;
static struct Gadget *DeferredXGad=NULL;
static struct Gadget *DeferredYGad=NULL;
static ULONG DeferredOffX=0;
static ULONG DeferredOffY=0;

void InitMoveWindow(UWORD left, UWORD fheight)
{
 struct DrawInfo *dri;
 char *s=AppStrings[MSG_MOVEWIN_DRAG_GAD];

 if (!MovePort) {
  MovePort=CreateMsgPort();
 }

 if (dri=GetScreenDrawInfo(PublicScreen)) {
  it.FrontPen=dri->dri_Pens[TEXTPEN];
  it.BackPen=dri->dri_Pens[BACKGROUNDPEN];
  FreeScreenDrawInfo(PublicScreen,dri);
 }

 it.ITextFont=&ScreenTextAttr;
 it.IText=s;

 ww=TextLength(&TmpRastPort,s,strlen(s))+2*INTERWIDTH;
 wh=fheight;
 g.Width=ww;
 g.Height=wh;
}

ULONG GetMoveWindowSignalMask(void)
{
 if (!MovePort) {
  return(0);
 }
 return(1UL<<MovePort->mp_SigBit);
}

void OpenMoveWindow(struct Window *w, struct Gadget *xgad,
                                      struct Gadget *ygad)
{
 if (MoveWinBusy || MoveWindowPtr || !MovePort) {
  return;
 }
 MoveWinBusy=TRUE;

 g.NextGadget=NULL;

 OldX=((struct StringInfo *) xgad->SpecialInfo)->LongInt+MoveWindowOffX;
 OldY=((struct StringInfo *) ygad->SpecialInfo)->LongInt+MoveWindowOffY;

 /*
  * Shared-port style setup from ModifyIDCMP autodoc:
  * OpenWindow with no IDCMP, set UserPort, then ModifyIDCMP(flags).
  */
 if (MoveWindowPtr=OpenWindowTags(NULL,WA_Left,       OldX,
                                       WA_Top,        OldY,
                                       WA_Width,      ww,
                                       WA_Height,     wh,
                                       WA_AutoAdjust, TRUE,
                                       WA_PubScreen,  PublicScreen,
                                       WA_Flags,      WFLG_BORDERLESS|
                                                      WFLG_RMBTRAP,
                                       WA_Gadgets,    &g,
                                       TAG_DONE)) {
  DrawBevelBox(MoveWindowPtr->RPort,0,0,ww,wh,GT_VisualInfo,ScreenVI,
                                              TAG_DONE);

  MoveWindowPtr->UserPort=MovePort;
  MoveWindowPtr->UserData=(BYTE *) HandleMoveWindowIDCMP;
  ModifyIDCMP(MoveWindowPtr,IDCMP_CHANGEWINDOW|IDCMP_INACTIVEWINDOW);
  GadWindow=w;
  XGad=xgad;
  YGad=ygad;
 }

 MoveWinBusy=FALSE;
}

/*
 * Close move window using CloseWindow autodoc shared-port cleanup.
 * Caller must have replied the current IDCMP message first (main.c /
 * deferred path does).
 */
void CloseMoveWindow(void)
{
 struct Window *mw;

 if (MoveWinBusy) {
  return;
 }
 mw=MoveWindowPtr;
 if (!mw) {
  return;
 }

 MoveWinBusy=TRUE;
 MoveWindowPtr=NULL;

 RemoveGList(mw,&g,-1);
 g.NextGadget=NULL;

 /* Same sequence as CloseWindowSafely() in AG/intuition CloseWindow EXAMPLE */
 Forbid();
 if (mw->UserPort) {
  StripIntuiMessages(mw->UserPort,mw);
 }
 mw->UserPort=NULL;
 ModifyIDCMP(mw,0L);
 Permit();

 CloseWindow(mw);

 GadWindow=NULL;
 XGad=NULL;
 YGad=NULL;

 MoveWinBusy=FALSE;
}

void HandleMoveWindowPort(void)
{
 struct IntuiMessage *msg;

 if (!MovePort || MoveWinBusy) {
  return;
 }

 while ((msg=(struct IntuiMessage *)GetMsg(MovePort))!=NULL) {
  HandleMoveWindowIDCMP(msg);
  ReplyMsg((struct Message *)msg);
 }
}

/* Queue open/close from an IDCMP handler; run after GT_ReplyIMsg. */
void RequestCloseMoveWindow(void)
{
 DeferredMoveCmd=MOVECMD_CLOSE;
}

void RequestOpenMoveWindow(struct Window *w, struct Gadget *xgad,
                           struct Gadget *ygad, ULONG offx, ULONG offy)
{
 DeferredMoveCmd=MOVECMD_OPEN;
 DeferredGadWin=w;
 DeferredXGad=xgad;
 DeferredYGad=ygad;
 DeferredOffX=offx;
 DeferredOffY=offy;
}

void ProcessDeferredMoveWindow(void)
{
 ULONG cmd;

 cmd=DeferredMoveCmd;
 DeferredMoveCmd=MOVECMD_NONE;

 if (cmd==MOVECMD_CLOSE) {
  CloseMoveWindow();
 } else if (cmd==MOVECMD_OPEN) {
  MoveWindowOffX=DeferredOffX;
  MoveWindowOffY=DeferredOffY;
  OpenMoveWindow(DeferredGadWin,DeferredXGad,DeferredYGad);
 }
}

void FreeMoveWindow(void)
{
 if (MoveWindowPtr) {
  CloseMoveWindow();
 }
 if (MovePort) {
  DeleteMsgPort(MovePort);
  MovePort=NULL;
 }
}

void *HandleMoveWindowIDCMP(struct IntuiMessage *msg)
{
 ULONG val;

 if (!MoveWindowPtr || MoveWinBusy) {
  return(NULL);
 }

 if (msg->Class!=IDCMP_CHANGEWINDOW) {
  return(NULL);
 }

 if ((val=MoveWindowPtr->LeftEdge)!=OldX) {
  OldX=val;
  if (XGad && GadWindow) {
   GT_SetGadgetAttrs(XGad,GadWindow,NULL,GTIN_Number,val-MoveWindowOffX,
                                         TAG_DONE);
  }
 }

 if ((val=MoveWindowPtr->TopEdge)!=OldY) {
  OldY=val;
  if (YGad && GadWindow) {
   GT_SetGadgetAttrs(YGad,GadWindow,NULL,GTIN_Number,val-MoveWindowOffY,
                                         TAG_DONE);
  }
 }

 return(NULL);
}
