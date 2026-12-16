/*
 * safety.c  V2.1
 *
 * safe delete functions
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "ToolManagerLib.h"

#include <string.h>

#ifdef TM_LOGGING
/* Crash breadcrumbs for prefs reload: AmigaZen:Toolbox/ToolManager.log.
   Only compiled in when TM_LOGGING is defined (see ToolManagerLib.h);
   release builds have TMLog()/TMLogU() compiled out completely. */
static BPTR TMLogFile=0;
static ULONG TMLogSeq=0;

/* Append decimal digits for seq without stdio (library is NOSTANDARDIO). */
static void TMLogDec(ULONG n, char *buf, int buflen)
{
 char tmp[12];
 int i;
 int j;

 if (buflen<2) {
  return;
 }
 if (n==0) {
  buf[0]='0';
  buf[1]='\0';
  return;
 }
 i=0;
 while (n && i<11) {
  tmp[i++]=(char)('0'+(n%10));
  n/=10;
 }
 j=0;
 while (i>0 && j<buflen-1) {
  buf[j++]=tmp[--i];
 }
 buf[j]='\0';
}

static void TMLogHex(ULONG n, char *buf)
{
 static const char hex[]="0123456789abcdef";
 int i;

 buf[0]='0';
 buf[1]='x';
 for (i=0; i<8; i++) {
  buf[2+i]=hex[(n>>((7-i)*4))&0xf];
 }
 buf[10]='\0';
}

void TMLog(const char *step)
{
 char line[192];
 char num[12];
 LONG len;
 int nlen;
 int slen;
 int i;

 if (!step || !DOSBase) {
  return;
 }

 TMLogSeq++;
 TMLogDec(TMLogSeq,num,sizeof(num));
 nlen=(int)strlen(num);
 slen=(int)strlen(step);
 if (nlen+1+slen+1>=(int)sizeof(line)) {
  slen=(int)sizeof(line)-nlen-3;
  if (slen<0) {
   slen=0;
  }
 }
 for (i=0; i<nlen; i++) {
  line[i]=num[i];
 }
 line[nlen]=' ';
 for (i=0; i<slen; i++) {
  line[nlen+1+i]=step[i];
 }
 line[nlen+1+slen]='\n';
 line[nlen+2+slen]='\0';
 len=(LONG)(nlen+2+slen);

 if (!TMLogFile) {
  TMLogFile=Open("AmigaZen:Toolbox/ToolManager.log",MODE_NEWFILE);
 }
 if (TMLogFile) {
  Write(TMLogFile,(APTR)line,len);
  Flush(TMLogFile);
 }
}

void TMLogU(const char *step, ULONG v)
{
 char hex[12];
 char line[192];
 char num[12];
 LONG len;
 int nlen;
 int slen;
 int i;

 if (!step || !DOSBase) {
  return;
 }

 TMLogSeq++;
 TMLogDec(TMLogSeq,num,sizeof(num));
 TMLogHex(v,hex);
 nlen=(int)strlen(num);
 slen=(int)strlen(step);
 /* "N step 0x........\n" */
 if (nlen+1+slen+1+10+1>=(int)sizeof(line)) {
  slen=(int)sizeof(line)-nlen-14;
  if (slen<0) {
   slen=0;
  }
 }
 for (i=0; i<nlen; i++) {
  line[i]=num[i];
 }
 line[nlen]=' ';
 for (i=0; i<slen; i++) {
  line[nlen+1+i]=step[i];
 }
 line[nlen+1+slen]=' ';
 for (i=0; i<10; i++) {
  line[nlen+2+slen+i]=hex[i];
 }
 line[nlen+12+slen]='\n';
 line[nlen+13+slen]='\0';
 len=(LONG)(nlen+13+slen);

 if (!TMLogFile) {
  TMLogFile=Open("AmigaZen:Toolbox/ToolManager.log",MODE_NEWFILE);
 }
 if (TMLogFile) {
  Write(TMLogFile,(APTR)line,len);
  Flush(TMLogFile);
 }
}
#endif /* TM_LOGGING */

/* Reply all pending ScreenNotify messages (required before Rem*Client). */
void DrainScreenNotifyPort(void)
{
 struct ScreenNotifyMessage *snm;

 if (!ScreenNotifyPort) {
  return;
 }
 while ((snm=(struct ScreenNotifyMessage *)GetMsg(ScreenNotifyPort))!=NULL) {
  ReplyMsg((struct Message *)snm);
 }
}

/* Reply all Workbench App* messages on AppMsgPort. */
void DrainAppMsgPort(void)
{
 struct AppMessage *msg;
 ULONG guard;

 if (!AppMsgPort) {
  return;
 }
 /* Guard against a corrupted mp_MsgList turning GetMsg into a spin. */
 for (guard=0; guard<256; guard++) {
  msg=(struct AppMessage *)GetMsg(AppMsgPort);
  if (!msg) {
   break;
  }
  ReplyMsg((struct Message *)msg);
 }
}

/* Reply all commodities messages on BrokerPort. */
void DrainBrokerPort(void)
{
 CxMsg *msg;
 ULONG guard;

 if (!BrokerPort) {
  return;
 }
 /* Guard against a corrupted mp_MsgList turning GetMsg into a spin.
    After DeleteCxObjAll(Broker), ReplyMsg can wedge commodities - only
    strip the port so DeleteMsgPort can finish. */
 for (guard=0; guard<256; guard++) {
  msg=(CxMsg *)GetMsg(BrokerPort);
  if (!msg) {
   break;
  }
  if (Broker) {
   ReplyMsg((struct Message *)msg);
  }
 }
}

/* Delete a CxObject and remove all associated messages from the BrokerPort */
void SafeDeleteCxObjAll(struct CxObj *cxobj, struct TMLink *tml)
{
 struct Message *msg;
 struct Node *succ;

 /* Delete commodities object */
 DeleteCxObjAll((CxObj *)cxobj);

 if (!BrokerPort || !tml) {
  return;
 }

 /* Strip only this link's messages in place (same technique as the
    intuition CloseWindowSafely autodoc). GetMsg()+PutMsg() of unrelated
    messages re-queued them behind each other and spun over them. */
 Forbid();
 msg=(struct Message *)BrokerPort->mp_MsgList.lh_Head;
 while ((succ=msg->mn_Node.ln_Succ)!=NULL) {
  if ((struct TMLink *)CxMsgID((CxMsg *)msg)==tml) {
   Remove((struct Node *)msg);
   ReplyMsg(msg);
  }
  msg=(struct Message *)succ;
 }
 Permit();
}

/* Remove all associated messages from the AppMsgPort */
static void RemoveAppMsgs(struct TMLink *tml)
{
 struct Message *msg;
 struct Node *succ;

 if (!AppMsgPort || !tml) {
  return;
 }

 /* Strip only this link's messages in place; see SafeDeleteCxObjAll. */
 Forbid();
 msg=(struct Message *)AppMsgPort->mp_MsgList.lh_Head;
 while ((succ=msg->mn_Node.ln_Succ)!=NULL) {
  if ((struct TMLink *)((struct AppMessage *)msg)->am_ID==tml) {
   Remove((struct Node *)msg);
   ReplyMsg(msg);
  }
  msg=(struct Message *)succ;
 }
 Permit();
}

/* Delete an AppMenu and remove all associated messages from the AppMsgPort */
void SafeRemoveAppMenuItem(void *appmenu, struct TMLink *tml)
{
 /* Remove AppMenu */
 if (appmenu) {
  RemoveAppMenuItem(appmenu);
 }

 /* Remove messages */
 RemoveAppMsgs(tml);
}

/* Delete an AppIcon and remove all associated messages from the AppMsgPort */
void SafeRemoveAppIcon(void *appicon, struct TMLink *tml)
{
 /* Remove AppIcon */
 RemoveAppIcon(appicon);

 /* Remove messages */
 RemoveAppMsgs(tml);
}

/* Delete an AppWindow and remove all associated messages from the AppMsgPort */
void SafeRemoveAppWindow(void *appwin, struct TMLink *tml)
{
 TMLogU("SafeRemoveAppWindow: begin", (ULONG)appwin);
 DEBUG_PUTSTR("SafeRemoveAppWindow: drain\n");

 /* Reply pending App* messages before RemoveAppWindow (otherwise WB can hang). */
 RemoveAppMsgs(tml);

 TMLog("SafeRemoveAppWindow: RemoveAppWindow");
 DEBUG_PUTSTR("SafeRemoveAppWindow: RemoveAppWindow\n");
 if (appwin) {
  RemoveAppWindow(appwin);
 }
 TMLog("SafeRemoveAppWindow: done");
 DEBUG_PUTSTR("SafeRemoveAppWindow: done\n");
}
