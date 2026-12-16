/*
 * movewindow.c  V2.2 / RAprefs
 *
 * Move window: drag a small window to set X/Y of an icon or dock. Works
 * with GadTools integer gadgets (dock window) or ReAction integer objects
 * (icon window, via OpenMoveWindowRA()).
 *
 * The move window lives on a private message port that main.c waits on
 * separately (GetMoveWindowSignalMask / HandleMoveWindowPort). It never
 * takes over SubWindowPort, so the edit window that opened it keeps getting
 * its events and can close it again with its Position gadget.
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "ToolManagerConf.h"
#include <gadgets/integer.h>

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
static Object *MoveRAXObj,*MoveRAYObj;
static ULONG OldX,OldY;
ULONG MoveWindowOffX,MoveWindowOffY;

/* Init move window */
void InitMoveWindow(UWORD left, UWORD fheight)
{
 struct DrawInfo *dri;
 char *s=AppStrings[MSG_MOVEWIN_DRAG_GAD];

 (void)left;

 if (!MovePort) {
  MovePort=CreateMsgPort();
 }

 /* Get screen draw info */
 if (dri=GetScreenDrawInfo(PublicScreen)) {
  /* Set pens for IntuiText */
  it.FrontPen=dri->dri_Pens[TEXTPEN];
  it.BackPen=dri->dri_Pens[BACKGROUNDPEN];

  FreeScreenDrawInfo(PublicScreen,dri);
 }

 /* Set gadget text & text attr */
 it.ITextFont=&ScreenTextAttr;
 it.IText=s;

 /* Calculate drag gadget & window sizes */
 ww=TextLength(&TmpRastPort,s,strlen(s))+2*INTERWIDTH;
 wh=fheight;
 g.Width=ww;
 g.Height=wh;
}

/* Signal bit of the private move window port (0 if no port) */
ULONG GetMoveWindowSignalMask(void)
{
 if (!MovePort) {
  return(0);
 }
 return(1UL<<MovePort->mp_SigBit);
}

/*
 * Open the borderless drag window at (x,y). Shared-port style setup from the
 * ModifyIDCMP autodoc: open with no IDCMP, attach our port, then set flags.
 */
static void OpenMoveWindowAt(struct Window *w, LONG x, LONG y)
{
 g.NextGadget=NULL;
 OldX=(ULONG)x;
 OldY=(ULONG)y;

 if (MoveWindowPtr=OpenWindowTags(NULL,WA_Left,       x,
                                       WA_Top,        y,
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
 }
}

/* Open move window (GadTools integer gadgets) */
void OpenMoveWindow(struct Window *w, struct Gadget *xgad,
                                      struct Gadget *ygad)
{
 if (MoveWinBusy || MoveWindowPtr || !MovePort || !xgad || !ygad) {
  return;
 }
 MoveWinBusy=TRUE;

 XGad=xgad;
 YGad=ygad;
 MoveRAXObj=NULL;
 MoveRAYObj=NULL;
 OpenMoveWindowAt(w,
   ((struct StringInfo *) xgad->SpecialInfo)->LongInt+(LONG)MoveWindowOffX,
   ((struct StringInfo *) ygad->SpecialInfo)->LongInt+(LONG)MoveWindowOffY);
 if (!MoveWindowPtr) {
  XGad=NULL;
  YGad=NULL;
 }

 MoveWinBusy=FALSE;
}

/* Open move window (ReAction integer objects) */
void OpenMoveWindowRA(struct Window *w, Object *xIntObj, Object *yIntObj)
{
 LONG x,y;

 if (MoveWinBusy || MoveWindowPtr || !MovePort || !xIntObj || !yIntObj) {
  return;
 }
 MoveWinBusy=TRUE;

 x=0;
 y=0;
 GetAttr(INTEGER_Number,xIntObj,(ULONG *)&x);
 GetAttr(INTEGER_Number,yIntObj,(ULONG *)&y);

 XGad=NULL;
 YGad=NULL;
 MoveRAXObj=xIntObj;
 MoveRAYObj=yIntObj;
 OpenMoveWindowAt(w,x+(LONG)MoveWindowOffX,y+(LONG)MoveWindowOffY);
 if (!MoveWindowPtr) {
  MoveRAXObj=NULL;
  MoveRAYObj=NULL;
 }

 MoveWinBusy=FALSE;
}

/* Move an open move window to the position typed into the X/Y gadgets */
void MoveMoveWindowTo(LONG x, LONG y)
{
 if (!MoveWindowPtr || MoveWinBusy) {
  return;
 }
 MoveWindow(MoveWindowPtr,x+(LONG)MoveWindowOffX-MoveWindowPtr->LeftEdge,
                          y+(LONG)MoveWindowOffY-MoveWindowPtr->TopEdge);
}

/* Close move window using CloseWindow autodoc shared-port cleanup */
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
 MoveRAXObj=NULL;
 MoveRAYObj=NULL;

 MoveWinBusy=FALSE;
}

/* Drain the private move window port (called from the main loop) */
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

/* Close the window and delete the private port at program exit */
void FreeMoveWindow(void)
{
 if (MoveWindowPtr) {
  CloseMoveWindow();
 }
 if (MovePort) {
  struct Message *msg;

  while (msg=GetMsg(MovePort)) ReplyMsg(msg);
  DeleteMsgPort(MovePort);
  MovePort=NULL;
 }
}

/* Handle move window IDCMP events: copy new position into X/Y gadgets */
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
  if (XGad && GadWindow)
   GT_SetGadgetAttrs(XGad,GadWindow,NULL,GTIN_Number,val-MoveWindowOffX,
                                         TAG_DONE);
  else if (MoveRAXObj)
   SetGadgetAttrs((struct Gadget *)MoveRAXObj,GadWindow,NULL,
                  INTEGER_Number,(LONG)(val-MoveWindowOffX),TAG_END);
 }

 if ((val=MoveWindowPtr->TopEdge)!=OldY) {
  OldY=val;
  if (YGad && GadWindow)
   GT_SetGadgetAttrs(YGad,GadWindow,NULL,GTIN_Number,val-MoveWindowOffY,
                                         TAG_DONE);
  else if (MoveRAYObj)
   SetGadgetAttrs((struct Gadget *)MoveRAYObj,GadWindow,NULL,
                  INTEGER_Number,(LONG)(val-MoveWindowOffY),TAG_END);
 }

 return(NULL);
}
