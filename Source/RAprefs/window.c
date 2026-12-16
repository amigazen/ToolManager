/*
 * window.c  V2.2 / RAprefs
 *
 * safe window close, disable and enable functions
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "ToolManagerConf.h"

/* Wait pointer image data */
__chip static const UWORD WaitPointer[]={
                                         0x0000, 0x0000,

                                         0x0400, 0x07c0,
                                         0x0000, 0x07c0,
                                         0x0100, 0x0380,
                                         0x0000, 0x07e0,
                                         0x07c0, 0x1ff8,
                                         0x1ff0, 0x3fec,
                                         0x3ff8, 0x7fde,
                                         0x3ff8, 0x7fbe,
                                         0x7ffc, 0xff7f,
                                         0x7efc, 0xffff,
                                         0x7ffc, 0xffff,
                                         0x3ff8, 0x7ffe,
                                         0x3ff8, 0x7ffe,
                                         0x1ff0, 0x3ffc,
                                         0x07c0, 0x1ff8,
                                         0x0000, 0x07e0,

                                         0x0000, 0x0000
                                        };

/*
 * IDCMP flags of windows that are currently disabled. ReAction windows get
 * extra IDCMP classes from window.class (IDCMPUPDATE for list browser
 * scrollers, NEWSIZE for relayout, GADGETDOWN, MOUSEMOVE...), so a fixed
 * flag set must not be restored on EnableWindow(). Up to four windows can be
 * disabled at once here (main -> edit -> list requester), eight is plenty.
 */
#define MAXDISABLED 8
static struct Window *DisabledWin[MAXDISABLED];
static ULONG          DisabledIDCMP[MAXDISABLED];

/*
 * StripIntuiMessages - from intuition autodoc CloseWindow() example.
 * Reply every IntuiMessage on mp that belongs to win. Caller must Forbid().
 */
void StripIntuiMessages(struct MsgPort *mp, struct Window *win)
{
 struct IntuiMessage *msg;
 struct Node *succ;

 if (!mp || !win) {
  return;
 }

 msg=(struct IntuiMessage *)mp->mp_MsgList.lh_Head;
 while ((succ=msg->ExecMessage.mn_Node.ln_Succ)!=NULL) {
  if (msg->IDCMPWindow==win) {
   Remove((struct Node *)msg);
   ReplyMsg((struct Message *)msg);
  }
  msg=(struct IntuiMessage *)succ;
 }
}

/*
 * Close a GadTools window.
 *
 * In RAprefs every sub-window gets its own Intuition-created UserPort
 * (ModifyIDCMP() on a window with no port), so CloseWindow() alone is
 * correct: Intuition replies anything still queued and deletes the port.
 * Never drain IDCMPPort here - that is the ReAction main window's port and
 * taking its messages off and putting them back corrupts window.class state.
 *
 * If a window ever is attached to the shared IDCMPPort, the NDK autodoc
 * CloseWindowSafely() sequence is used instead: Forbid, strip this window's
 * messages, clear UserPort so Intuition does not free the shared port,
 * ModifyIDCMP(0), Permit, CloseWindow.
 */
void CloseWindowSafely(struct Window *w)
{
 ULONG i;

 if (!w) {
  return;
 }

 DEBUG_PRINTF("CloseWindowSafely: 0x%08lx\n",w);

 /* Forget a pending disable for this window */
 for (i=0; i<MAXDISABLED; i++) {
  if (DisabledWin[i]==w) {
   DisabledWin[i]=NULL;
  }
 }

 if (w->UserPort && (w->UserPort==IDCMPPort)) {
  Forbid();
  StripIntuiMessages(w->UserPort,w);
  w->UserPort=NULL;
  ModifyIDCMP(w,0L);
  Permit();
 }

 CloseWindow(w);

 DEBUG_PRINTF("Window closed\n",0);
}

/* Disable a window */
void DisableWindow(struct Window *w, struct Requester *req)
{
 ULONG i;
 ULONG freeslot;

 if (!w) {
  return;
 }

 /* Remember current IDCMP flags (only on the first disable) */
 freeslot=MAXDISABLED;
 for (i=0; i<MAXDISABLED; i++) {
  if (DisabledWin[i]==w) {
   break;
  }
  if (!DisabledWin[i] && (freeslot==MAXDISABLED)) {
   freeslot=i;
  }
 }
 if ((i==MAXDISABLED) && (freeslot<MAXDISABLED)) {
  DisabledWin[freeslot]=w;
  DisabledIDCMP[freeslot]=w->IDCMPFlags;
 }

 /* Disable IDCMP (keep a port: a zero mask would free an Intuition port) */
 ModifyIDCMP(w,IDCMP_REFRESHWINDOW);

 /* Block window input */
 Request(req,w);

 /* Set wait pointer */
 if (OSV39)
  SetWindowPointer(w,WA_BusyPointer,TRUE,TAG_DONE);
 else
  SetPointer(w,(UWORD *)WaitPointer,16,16,-6,0);
}

/*
 * Enable a window. Restores the IDCMP flags saved by DisableWindow(); idcmp
 * is only used when the window was not disabled through DisableWindow().
 */
void EnableWindow(struct Window *w, struct Requester *req, ULONG idcmp)
{
 ULONG i;

 if (!w) {
  return;
 }

 for (i=0; i<MAXDISABLED; i++) {
  if (DisabledWin[i]==w) {
   idcmp=DisabledIDCMP[i];
   DisabledWin[i]=NULL;
   break;
  }
 }

 /* Clear wait pointer */
 if (OSV39)
  SetWindowPointer(w,TAG_DONE);
 else
  ClearPointer(w);

 /* Enable window input */
 EndRequest(req,w);

 /* Enable IDCMP */
 ModifyIDCMP(w,idcmp);
}
