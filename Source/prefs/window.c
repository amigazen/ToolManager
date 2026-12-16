/*
 * window.c  V2.1
 *
 * safe window close function
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "ToolManagerConf.h"

#include <stdio.h>
#include <string.h>

#ifdef TM_LOGGING
/* Crash breadcrumbs for Save/Use while commodity runs: flushed file log.
   Only compiled in when TM_LOGGING is defined (see ToolManagerConf.h). */
static BPTR PrefLogFile=0;
static ULONG PrefLogSeq=0;

void PrefLog(const char *step)
{
 char line[192];
 LONG len;

 if (!step || !DOSBase) {
  return;
 }

 PrefLogSeq++;
 sprintf(line,"%lu %s\n",(unsigned long)PrefLogSeq,step);
 len=(LONG)strlen(line);

 if (!PrefLogFile) {
  PrefLogFile=Open("AmigaZen:Toolbox/TMPrefs.log",MODE_NEWFILE);
 }
 if (PrefLogFile) {
  Write(PrefLogFile,(APTR)line,len);
  Flush(PrefLogFile);
 }
}

void PrefLogU(const char *step, ULONG v)
{
 char line[192];
 LONG len;

 if (!step || !DOSBase) {
  return;
 }

 PrefLogSeq++;
 sprintf(line,"%lu %s 0x%08lx\n",(unsigned long)PrefLogSeq,step,
         (unsigned long)v);
 len=(LONG)strlen(line);

 if (!PrefLogFile) {
  PrefLogFile=Open("AmigaZen:Toolbox/TMPrefs.log",MODE_NEWFILE);
 }
 if (PrefLogFile) {
  Write(PrefLogFile,(APTR)line,len);
  Flush(PrefLogFile);
 }
}
#endif /* TM_LOGGING */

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
 * StripIntuiMessages - from intuition autodoc CloseWindow() example.
 * Reply every IntuiMessage on mp that belongs to win.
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
 * CloseWindowSafely - sequence from NDK Autodocs AG/intuition CloseWindow()
 * EXAMPLE for windows that share a UserPort.
 */
void CloseWindowSafely(struct Window *w)
{
 if (!w) {
  return;
 }

 Forbid();

 if (w->UserPort) {
  StripIntuiMessages(w->UserPort,w);
 }

 /* clear UserPort so Intuition will not free it */
 w->UserPort=NULL;

 /* tell Intuition to stop sending more messages */
 ModifyIDCMP(w,0L);

 Permit();

 CloseWindow(w);
}

/* Disable a window */
void DisableWindow(struct Window *w, struct Requester *req)
{
 /* Disable IDCMP */
 ModifyIDCMP(w,IDCMP_REFRESHWINDOW);

 /* Block window input */
 Request(req,w);

 /* Set wait pointer */
 if (OSV39)
  SetWindowPointer(w,WA_BusyPointer,TRUE,TAG_DONE);
 else
  SetPointer(w,(UWORD *)WaitPointer,16,16,-6,0);
}

/* Enable a window */
void EnableWindow(struct Window *w, struct Requester *req, ULONG idcmp)
{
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
