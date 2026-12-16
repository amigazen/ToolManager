/*
 * handler.c  V2.1.07
 *
 * handler main loop
 *
 * (c) 1990-1996 Stefan Becker
 */

#include "ToolManagerLib.h"

/* Constant strings */
static const char WBName[] = "Workbench";

/* misc. data */
static BOOL TimerOpen=FALSE;
extern struct DosLibrary *DOSBase=NULL;
struct Library *CxBase=NULL;
struct Library *UtilityBase=NULL;
extern struct IntuitionBase *IntuitionBase=NULL;
extern struct GfxBase *GfxBase=NULL;
struct Library *GadToolsBase=NULL;
struct Library *NIPCBase=NULL;
struct Library *ScreenNotifyBase=NULL;
extern const char DosName[];
extern struct Library *LibBase;
static struct NotifyRequest PrefsNotify;
static APTR ScreenNotifyHandle1=NULL;
static APTR ScreenNotifyHandle2=NULL;
static APTR ScreenNotifyHandle3=NULL;
static ULONG EntitySignal=-1;
static ULONG NotifySignal=-1;
static UBYTE *HostNameBuffer=NULL;
#define HOSTNAMEBUFLEN 256
static BOOL NotifyActive=FALSE;

/* StartNotify() / EndNotify() (V36): zero NotifyRequest before first use and after
   every EndNotify() before StartNotify() again; set only NRF_SEND_SIGNAL or
   NRF_SEND_MESSAGE in nr_Flags. Each StartNotify() needs exactly one EndNotify(). */
static char PrefsNotifyPath[TMPREFSPATHLEN];

static void ClearPrefsNotifySignal(void)
{
 if (NotifySignal!=(ULONG)-1) {
  SetSignal(0,1L<<NotifySignal);
 }
}

static void InitPrefsNotify(void)
{
 memset(&PrefsNotify, 0, sizeof(PrefsNotify));
 /* Watch the path ReadConfig actually used (official or legacy). Point at
    the private PrefsNotifyPath copy: PrefsFileName is rewritten by every
    ReadConfig while the request is still active. */
 PrefsNotify.nr_Name=(STRPTR)PrefsNotifyPath;
 PrefsNotify.nr_Flags=NRF_SEND_SIGNAL;
 PrefsNotify.nr_stuff.nr_Signal.nr_Task=FindTask(NULL);
 PrefsNotify.nr_stuff.nr_Signal.nr_SignalNum=NotifySignal;
}

static void StopPrefsNotify(void)
{
 if (NotifyActive) {
  EndNotify(&PrefsNotify);
  NotifyActive=FALSE;
 }
 memset(&PrefsNotify, 0, sizeof(PrefsNotify));
 PrefsNotifyPath[0]='\0';
}

/*
 * Arm (or re-arm) prefs notify on PrefsFileName.
 * Keep the watch across reloads - EndNotify/StartNotify every time was what
 * produced settle signals and led to ignore-count hacks. Only re-arm when the
 * watched path changes (legacy -> official migration). Drop any pending
 * signal bit when arming; do not ignore later real writes.
 */
static void StartPrefsNotify(void)
{
 if (NotifyActive && PrefsNotifyPath[0] &&
     !strcmp(PrefsNotifyPath,PrefsFileName)) {
  TMLog("StartPrefsNotify: already watching");
  TMLog(PrefsFileName);
  return;
 }

 if (NotifyActive) {
  TMLog("StartPrefsNotify: path changed, re-arm");
  StopPrefsNotify();
 }

 strcpy(PrefsNotifyPath,PrefsFileName);
 InitPrefsNotify();
 ClearPrefsNotifySignal();
 if (StartNotify(&PrefsNotify)) {
  NotifyActive=TRUE;
  ClearPrefsNotifySignal();
  TMLog("StartPrefsNotify: ok");
  TMLog(PrefsFileName);
 } else {
  PrefsNotifyPath[0]='\0';
  TMLog("StartPrefsNotify: FAIL");
  TMLog(PrefsFileName);
 }
}

static BOOL ConfigReloadPending=FALSE;
static BOOL ConfigReadPending=FALSE;

/* Open handler resources */
static BOOL OpenResources(void)
{
 if (!(LibraryPort=CreateMsgPort()))                       return(FALSE);
 if (!(DOSBase=(struct DosLibrary *)OpenLibrary(DosName,37))) return(FALSE);
 if (!(CxBase=OpenLibrary("commodities.library",37)))      return(FALSE);
 if (!(UtilityBase=OpenLibrary("utility.library",37)))     return(FALSE);
 if (!(IntuitionBase=(struct IntuitionBase *)
                      OpenLibrary("intuition.library",37))) return(FALSE);
 if (!(GfxBase=(struct GfxBase *)OpenLibrary("graphics.library",37))) return(FALSE);
 if (!(GadToolsBase=OpenLibrary("gadtools.library",37)))   return(FALSE);
 if (!(DummyPort=CreateMsgPort()))                         return(FALSE);
 if (!(IDCMPPort=CreateMsgPort()))                         return(FALSE);
 if (!(TimerPort=CreateMsgPort()))                         return(FALSE);
 if (!(AppMsgPort=CreateMsgPort()))                        return(FALSE);
 if (!(BrokerPort=CreateMsgPort()))                        return(FALSE);
 if (!(deftimereq=CreateIORequest(TimerPort,sizeof(struct timerequest))))
                                                           return(FALSE);
 if (OpenDevice(TIMERNAME,UNIT_MICROHZ,(struct IORequest *) deftimereq,
                0))                                        return(FALSE);
 TimerOpen=TRUE;
 if (!(PrivateTMHandle=AllocMem(sizeof(struct TMHandle),MEMF_PUBLIC)))
                                                           return(FALSE);
 if (!(InternalAllocTMHandle(PrivateTMHandle)))            return(FALSE);
 if ((NotifySignal=AllocSignal(-1))==-1)                   return(FALSE);
 /* Arm notify after first ReadConfig (HandlerEntry). Do not CreateDir on
    ENV: during startup - that can block the handler before CxBroker. */
 ResolvePrefsFileName();
 NotifyActive=FALSE;
 PrefsNotifyPath[0]='\0';
 BrokerData.nb_Port=BrokerPort;

 /* Get locale stuff */
 GetLocale();

 if (!(Broker=CxBroker(&BrokerData,NULL)))                 return(FALSE);

 /* Copy path from Workbench process */
 {
  struct Process *wbproc=(struct Process *) FindTask(WBName);

  /* Task found? Make sure it IS a process */
  if (wbproc && (wbproc->pr_Task.tc_Node.ln_Type==NT_PROCESS)) {
   /* It is a process */
   struct CommandLineInterface *wbcli=BADDR(wbproc->pr_CLI);

   /* Make sure it is a CLI process */
   if (wbcli) {
    /* It is a CLI process */
    struct PathList *dummy;

    /* Copy it's path into global path */
    if (!CopyPathList(&GlobalPath,&dummy,
                      (struct PathList *) BADDR(wbcli->cli_CommandDir)))
     return(FALSE);
   }
  }
 }

 /* Get ScreenNotify stuff */
 if (ScreenNotifyBase=OpenLibrary("screennotify.library", 0)) {

  /* Allocate message port */
  if (!(ScreenNotifyPort=CreateMsgPort())) return(FALSE);

  /* Add handler as client */
  ScreenNotifyHandle1=AddCloseScreenClient(NULL, ScreenNotifyPort, 0);
  ScreenNotifyHandle2=AddPubScreenClient(ScreenNotifyPort, 0);
  ScreenNotifyHandle3=AddWorkbenchClient(ScreenNotifyPort, 0);
 }

 /* Get network stuff */
 if (NIPCBase=OpenLibrary("nipc.library",37)) {
  /* Create local public entity */
  if (!(LocalEntity=CreateEntity(ENT_AllocSignal, &EntitySignal,
                                 ENT_Name,        ToolManagerName,
                                 ENT_Public,      TRUE,
                                 TAG_DONE)))
   return(FALSE);

  if (!(HostNameBuffer=AllocMem(HOSTNAMEBUFLEN,MEMF_PUBLIC))) return(FALSE);
 }

 /* All OK. */
 return(TRUE);
}

/* Free handler resources */
static void FreeResources(void)
{
 ULONG tries;
 BOOL snstuck;

 snstuck=FALSE;
 TMLog("FreeResources: begin");

 if (HostNameBuffer) {
  FreeMem(HostNameBuffer,HOSTNAMEBUFLEN);
  HostNameBuffer=NULL;
 }
 if (LocalEntity) {
  TMLog("FreeResources: DeleteEntity");
  DeleteEntity(LocalEntity);
  LocalEntity=NULL;
  EntitySignal=-1;
 }
 if (NIPCBase) {
  CloseLibrary(NIPCBase);
  NIPCBase=NULL;
 }

 /* Reply pending ScreenNotify msgs while Rem*Client retries. Without
    ReplyMsg, InformClients holds the client-list semaphore forever and
    Rem* returns FALSE. Bound retries - never take the address of Rem*
    (they are pragma libcalls, not linkable C symbols). */
 TMLog("FreeResources: ScreenNotify Rem*");
 DrainScreenNotifyPort();
 if (ScreenNotifyHandle3) {
  TMLog("FreeResources: RemWorkbenchClient");
  for (tries=0; tries<40; tries++) {
   DrainScreenNotifyPort();
   if (RemWorkbenchClient(ScreenNotifyHandle3)) {
    break;
   }
   Delay(5);
  }
  if (tries>=40) {
   snstuck=TRUE;
  }
  ScreenNotifyHandle3=NULL;
 }
 if (ScreenNotifyHandle2) {
  TMLog("FreeResources: RemPubScreenClient");
  for (tries=0; tries<40; tries++) {
   DrainScreenNotifyPort();
   if (RemPubScreenClient(ScreenNotifyHandle2)) {
    break;
   }
   Delay(5);
  }
  if (tries>=40) {
   snstuck=TRUE;
  }
  ScreenNotifyHandle2=NULL;
 }
 if (ScreenNotifyHandle1) {
  TMLog("FreeResources: RemCloseScreenClient");
  for (tries=0; tries<40; tries++) {
   DrainScreenNotifyPort();
   if (RemCloseScreenClient(ScreenNotifyHandle1)) {
    break;
   }
   Delay(5);
  }
  if (tries>=40) {
   snstuck=TRUE;
  }
  ScreenNotifyHandle1=NULL;
 }
 /* A client that could not be removed still points at ScreenNotifyPort;
    deleting the port (or expunging the library) would make
    screennotify.library PutMsg into freed memory. Leak both instead. */
 if (snstuck) {
  TMLog("FreeResources: ScreenNotify client stuck, keeping port");
  ScreenNotifyPort=NULL;
  ScreenNotifyBase=NULL;
 }
 if (ScreenNotifyPort) {
  DrainScreenNotifyPort();
  DeleteMsgPort(ScreenNotifyPort);
  ScreenNotifyPort=NULL;
 }
 if (ScreenNotifyBase) {
  CloseLibrary(ScreenNotifyBase);
  ScreenNotifyBase=NULL;
 }

 TMLog("FreeResources: FreePathList");
 FreePathList(GlobalPath); /* FreePath checks for NULL */
 GlobalPath=NULL;

 /* Broker goes away only after object CxObjs were deleted. Drain, settle,
    then DeleteCxObjAll - never leave the broker allocated. */
 TMLog("FreeResources: Broker");
 DrainBrokerPort();
 if (Broker) {
  Delay(5);
  DrainBrokerPort();
  TMLog("FreeResources: DeleteCxObjAll Broker");
  DeleteCxObjAll(Broker);
  Broker=NULL;
  Delay(5);
 }
 /* After DeleteCxObjAll(Broker), do not ReplyMsg on this port - strip only. */
 DrainBrokerPort();
 TMLog("FreeResources: Broker done");

 FreeLocale();
 StopPrefsNotify();
 if (NotifySignal != -1) {
  FreeSignal(NotifySignal);
  NotifySignal=-1;
 }
 if (PrivateTMHandle) {
  FreeMem(PrivateTMHandle,sizeof(struct TMHandle));
  PrivateTMHandle=NULL;
 }

 TMLog("FreeResources: ForceCloseWorkbench");
 ForceCloseWorkbench();

 /* All timer IORequests must be finished before CloseDevice. */
 TMLog("FreeResources: timer CloseDevice");
 DiscardPendingTimerIO();
 if (TimerOpen) {
  CloseDevice((struct IORequest *) deftimereq);
  TimerOpen=FALSE;
 }
 if (deftimereq) {
  DeleteIORequest(deftimereq);
  deftimereq=NULL;
 }

 if (BrokerPort) {
  DrainBrokerPort();
  DeleteMsgPort(BrokerPort);
  BrokerPort=NULL;
 }
 if (AppMsgPort) {
  DrainAppMsgPort();
  DeleteMsgPort(AppMsgPort);
  AppMsgPort=NULL;
 }
 if (TimerPort) {
  DiscardPendingTimerIO();
  DeleteMsgPort(TimerPort);
  TimerPort=NULL;
 }
 if (IDCMPPort) {
  {
   struct IntuiMessage *imsg;
   ULONG guard;

   /* Raw GetMsg/ReplyMsg only - GT_ReplyIMsg can re-enter gadtools
      refresh on a window that is already closed and wedge the OS. */
   for (guard=0; guard<256; guard++) {
    imsg=(struct IntuiMessage *)GetMsg(IDCMPPort);
    if (!imsg) {
     break;
    }
    ReplyMsg((struct Message *)imsg);
   }
  }
  /* Do not DeleteMsgPort(IDCMPPort) on exit: Intuition may still hold a
     reference after SafeCloseWindow and RemPort/FreeSignal wedges. The
     handler process is about to die; leaking this port is safer. */
  IDCMPPort=NULL;
 }
 if (DummyPort) {
  {
   struct Message *dmsg;
   ULONG guard;

   for (guard=0; guard<32; guard++) {
    dmsg=GetMsg(DummyPort);
    if (!dmsg) {
     break;
    }
   }
  }
  DeleteMsgPort(DummyPort);
  DummyPort=NULL;
 }

 CloseDiskfontLibrary();

 if (GadToolsBase) {
  CloseLibrary(GadToolsBase);
  GadToolsBase=NULL;
 }
 if (GfxBase) {
  CloseLibrary((struct Library *)GfxBase);
  GfxBase=NULL;
 }
 if (IntuitionBase) {
  CloseLibrary((struct Library *) IntuitionBase);
  IntuitionBase=NULL;
 }
 if (UtilityBase) {
  CloseLibrary(UtilityBase);
  UtilityBase=NULL;
 }
 if (CxBase) {
  TMLog("FreeResources: CloseLibrary commodities");
  Delay(5);
  CloseLibrary(CxBase);
  CxBase=NULL;
 }
 if (DOSBase) {
  CloseLibrary((struct Library *)DOSBase);
  DOSBase=NULL;
 }
 if (LibraryPort) {
  DeleteMsgPort(LibraryPort);
  LibraryPort=NULL;
 }
 TMLog("FreeResources: end");
}

/* Screen open event */
static void ScreenOpenEvent(char *name)
{
 struct TMObject *tmobj;

 tmobj=(struct TMObject *)GetHead(&PrivateTMHandle->tmh_ObjectLists[TMOBJTYPE_DOCK]);

 /* Traverse list */
 while (tmobj) {
  /* Open dock */
  ScreenOpenRequest(tmobj, name);

  /* Get next object */
  tmobj=(struct TMObject *)GetSucc((struct Node *)tmobj);
 }
}

/* Screen close event */
static void ScreenCloseEvent(struct Screen *s)
{
 struct TMObject *tmobj;

 tmobj=(struct TMObject *)GetHead(&PrivateTMHandle->tmh_ObjectLists[TMOBJTYPE_DOCK]);

 /* Traverse list */
 while (tmobj) {
  /* Close dock */
  ScreenCloseRequest(tmobj, s);

  /* Get next object */
  tmobj=(struct TMObject *)GetSucc((struct Node *)tmobj);
 }
}

/* handler main entry point */
__SAVE_DS__ void HandlerEntry(void)
{
 ULONG sigmask,lpsig,ipsig,tpsig,apsig,bpsig,nwsig,npsig,scsig;

 TMLog("Handler: OpenResources");
 /* Get resources */
 if (!OpenResources()) {
  TMLog("Handler: OpenResources FAIL");
  FreeResources();
  return;
 }
 TMLog("Handler: OpenResources ok");

 /* Read config (docks may open). Arm ENV notify only after that. */
 if (!Closing) {
  TMLog("Handler: initial ReadConfig");
  ReadConfig();
  StartPrefsNotify();
  TMLog("Handler: initial StartPrefsNotify done");
 }

 /* Build signal masks */
 lpsig=1L<<LibraryPort->mp_SigBit;
 ipsig=1L<<IDCMPPort->mp_SigBit;
 tpsig=1L<<TimerPort->mp_SigBit;
 apsig=1L<<AppMsgPort->mp_SigBit;
 bpsig=1L<<BrokerPort->mp_SigBit;
 if (EntitySignal != -1)
  nwsig=1L<<EntitySignal;
 else
  nwsig=0;
 npsig=1L<<NotifySignal;
 scsig=(ScreenNotifyPort != NULL) ? (1L << ScreenNotifyPort->mp_SigBit) : 0;

 sigmask=ipsig|lpsig|tpsig|apsig|bpsig|nwsig|npsig|scsig|SIGBREAKF_CTRL_F;

 /* Activate broker */
 ActivateCxObj(Broker,TRUE);

 /* Wait until the end...*/
 while (!Closing || (LibBase->lib_OpenCnt>0)) {
  ULONG gotsigs;

  /* Reload at loop top so timer/IDCMP ports are in a clean state first. */
  if (ConfigReadPending) {
   ConfigReadPending=FALSE;
   TMLog("Reload: ReadConfig begin");
   DEBUG_PUTSTR("Reload: ReadConfig\n");
   ReadConfig();
   TMLog("Reload: ReadConfig done");
   /* Re-arm only if PrefsFileName changed; else keep existing watch. */
   StartPrefsNotify();
   /* Drop notifies that arrived while we held the file open for read. */
   ClearPrefsNotifySignal();
   DEBUG_PUTSTR("Reload: done\n");
   continue;
  }

  if (ConfigReloadPending) {
   ConfigReloadPending=FALSE;
   TMLog("Reload: free begin (prefs changed)");
   DEBUG_PUTSTR("Preferences changed!\n");
   /* Let the prefs writer finish Close/SetProtection; coalesce Open+Close. */
   Delay(10);
   ClearPrefsNotifySignal();
   /* Keep StartNotify armed across reload - no settle flood from re-arm. */
   TMLog("Reload: InternalFreeTMHandle");
   InternalFreeTMHandle(PrivateTMHandle);
   TMLog("Reload: InternalFreeTMHandle done");
   DEBUG_PUTSTR("Reload: config free\n");
   TMLog("Reload: FreeConfig");
   FreeConfig();
   TMLog("Reload: FreeConfig done");
   /* Yield so Intuition can finish window teardown before we open docks again. */
   Delay(0);
   TMLog("Reload: set ConfigReadPending");
   ConfigReadPending=TRUE;
   continue;
  }

  /* Wait for events */
  DEBUG_PUTSTR("Handler: Waiting for messages...\n")
  gotsigs=Wait(sigmask);

  /* Got an IDCMP event? (only dock objects!) */
  if (gotsigs & ipsig) HandleIDCMPEvents();

  /* Got a timer event? */
  if (gotsigs & tpsig) {
   struct Message *msg;

   /* GetMsg removes each completed reply. Do not WaitIO/AbortIO after GetMsg
      - the request is already complete. Activate may SendIO a new request. */
   while ((msg=(struct Message *)GetMsg(TimerPort))!=NULL) {
    struct TMTimerReq *tr=(struct TMTimerReq *)msg;

    if (tr->tmtr_Link) {
     CallActivateTMObject(tr->tmtr_Link,NULL);
    }
   }
  }

  /* Got a Workbench App* message? */
  if (gotsigs & apsig) {
   struct AppMessage *msg;

   /* Empty message queue */
   while (msg=(struct AppMessage *) GetMsg(AppMsgPort)) {
    /* Commodities Inactive: accept drops but do not run tools. */
    if (!AreDocksBrokerDisabled()) {
     CallActivateTMObject((struct TMLink *) msg->am_ID,msg);
    }

    /* Reply message */
    ReplyMsg((struct Message *) msg);
   }
  }

  /* Got a Commodities event? */
  if (gotsigs & bpsig) {
   CxMsg *msg;
   LONG pendingVis;
   ULONG visPass;

   /* Coalesce APPEAR/DISAPPEAR to the last command in each drain. A second
      pass picks up visibility cmds that arrived during a slow Show/Hide. */
   for (visPass=0; visPass<2; visPass++) {
    pendingVis=0;

    while (msg=(CxMsg *) GetMsg(BrokerPort)) {

     DEBUG_PRINTF("Commodities event (0x%08lx)\n",CxMsgType(msg));

     switch (CxMsgType(msg)) {
      case CXM_IEVENT:
       if (!AreDocksBrokerDisabled()) {
        CallActivateTMObject((struct TMLink *) CxMsgID(msg),NULL);
       }
       break;

      case CXM_COMMAND:
       switch (CxMsgID(msg)) {
        case CXCMD_DISABLE:
         ActivateCxObj(Broker,FALSE);
         SetDocksBrokerDisabled(TRUE);
         break;

        case CXCMD_ENABLE:
         ActivateCxObj(Broker,TRUE);
         SetDocksBrokerDisabled(FALSE);
         break;

        case CXCMD_APPEAR:
        case CXCMD_UNIQUE:
         /* Last visibility cmd in this drain wins; busy rejects nested. */
         if (!DockVisibilityBusy()) {
          pendingVis=CXCMD_APPEAR;
         }
         break;

        case CXCMD_DISAPPEAR:
         if (!DockVisibilityBusy()) {
          pendingVis=CXCMD_DISAPPEAR;
         }
         break;

        case CXCMD_KILL:
         Closing=TRUE;
         break;
       }
       break;
     }

     ReplyMsg((struct Message *) msg);
    }

    if (pendingVis==CXCMD_APPEAR) {
     ShowAllDockWindows();
    } else if (pendingVis==CXCMD_DISAPPEAR) {
     HideAllDockWindows();
    } else {
     break;
    }
   }
  }

  /* Got a network event? */
  if (gotsigs & nwsig) {
   struct Transaction *trans;

   /* Empty transaction queue */
   while (trans=GetTransaction(LocalEntity)) {
    struct TMLink *tml=NULL;
    ULONG errcode=ENVOYERR_APP;

    /* Get host name of remote machine */
    if (GetHostName(trans->trans_SourceEntity,HostNameBuffer,HOSTNAMEBUFLEN))

     /* Search Access object (with full host name) */
     if (!(tml=AddLinkTMObject(PrivateTMHandle,HostNameBuffer,TMOBJTYPE_ACCESS,
                               NULL,NULL))) {
      char *realm;

      /* Locate realm part */
      if (realm=strchr(HostNameBuffer,':')) {
       /* Set string terminator */
       *realm='\0';

       /* Search Access object (with realm name) */
       tml=AddLinkTMObject(PrivateTMHandle,HostNameBuffer,TMOBJTYPE_ACCESS,
                               NULL,NULL);
      }
     }

    DEBUG_PRINTF("Host name: '%s'\n",HostNameBuffer);

    /* Object not found? */
    if (!tml)
     /* Search default Access object */
     tml=AddLinkTMObject(PrivateTMHandle,"anyone",TMOBJTYPE_ACCESS,NULL,NULL);

    DEBUG_PRINTF("Link: 0x%08lx\n",tml);

    /* Object found? */
    if (tml) {
     /* Yes, activate Access object */
     CallActivateTMObject(tml,trans->trans_RequestData);

     /* Remove link */
     RemLinkTMObject(tml);

     /* All OK (hope so :-) */
     errcode=ENVOYERR_NOERROR;
    }

    /* Reply transaction */
    trans->trans_Error=errcode;
    ReplyTransaction(trans);
   }
  }

  /* Got a command from the library interface? */
  if (gotsigs & lpsig) {
   struct TMHandle *handle;

   /* Empty message queue */
   while (handle=(struct TMHandle *) GetMsg(LibraryPort)) {
    BOOL rc=FALSE;

    DEBUG_PRINTF("Got command (%1lx)\n",handle->tmh_Command);

    /* What command did we receive? */
    switch (handle->tmh_Command) {
     case TMIPC_AllocTMHandle:  rc=InternalAllocTMHandle(handle);
                                break;

     case TMIPC_FreeTMHandle:   rc=InternalFreeTMHandle(handle);
                                break;

     case TMIPC_CreateTMObject: rc=InternalCreateTMObject(handle,
                                                          handle->tmh_Object,
                                                          handle->tmh_Type,
                                                          handle->tmh_Tags);
                                break;

     case TMIPC_DeleteTMObject: rc=InternalDeleteTMObject(handle,
                                                          handle->tmh_Object);
                                break;

     case TMIPC_ChangeTMObject: rc=InternalChangeTMObject(handle,
                                                          handle->tmh_Object,
                                                          handle->tmh_Tags);
                                break;
    }

    /* Reply message */
    handle->tmh_Command=rc;
    DEBUG_PRINTF("Command reply (%1lx)\n",handle->tmh_Command);
    ReplyMsg((struct Message *) handle);
   }
  }

  /* Got a configuration file notification event? */
  if (gotsigs & npsig) {
   if (ConfigReloadPending || ConfigReadPending) {
    /* Already reloading - one pass is enough (Open+Close, SetProtection). */
    TMLog("notify: coalesced (reload already pending)");
   } else {
    TMLog("notify: ENV prefs signal");
    ConfigReloadPending=TRUE;
   }
  }

  /* Got a Workbench Close/Open event? */
  if (gotsigs & scsig) {
   struct ScreenNotifyMessage *snm;

   DEBUG_PUTSTR("ScreenNotify event!\n");

   /* Retrieve message from port */
   while (snm=(struct ScreenNotifyMessage *)GetMsg(ScreenNotifyPort)) {

    /* Which event? */
    switch (snm->snm_Type) {
     case SCREENNOTIFY_TYPE_CLOSESCREEN:
      ScreenCloseEvent((struct Screen *)snm->snm_Value);
      break;

     case SCREENNOTIFY_TYPE_PUBLICSCREEN:
      ScreenOpenEvent(((struct PubScreenNode *)snm->snm_Value)->psn_Node.ln_Name);
      break;

     case SCREENNOTIFY_TYPE_PRIVATESCREEN:
      ScreenCloseEvent(((struct PubScreenNode *)snm->snm_Value)->psn_Screen);
      break;

     case SCREENNOTIFY_TYPE_WORKBENCH:
      /* Close or open event? */
      switch ((ULONG)snm->snm_Value) {
       case 0: {
         struct Screen *s;

         /* Lock Workbench screen */
         if (s=LockPubScreen(WBName)) {
          /* Close docks */
          ScreenCloseEvent(s);

          /* Unlock Workbench screen */
          UnlockPubScreen(NULL, s);
         }
        }
        break;

       case 1:
        ScreenOpenEvent((char *)WBName);
        break;
      }
      break;
    }

    /* Reply message */
    ReplyMsg((struct Message *)snm);
   }
  }
 }

 /* Deactivate broker */
 TMLog("Exit: ActivateCxObj FALSE");
 ActivateCxObj(Broker,FALSE);

 /* EndNotify before tearing down docks/windows - safer than doing it
    later in FreeResources after DeleteCxObjAll. */
 TMLog("Exit: StopPrefsNotify");
 StopPrefsNotify();
 TMLog("Exit: StopPrefsNotify done");

 TMLog("Exit: InternalFreeTMHandle");
 InternalFreeTMHandle(PrivateTMHandle);
 TMLog("Exit: FreeConfig");
 FreeConfig();
 TMLog("Exit: FreeConfig done");

 TMLog("Exit: DiscardPendingTimerIO");
 DiscardPendingTimerIO();
 TMLog("Exit: DiscardPendingTimerIO done");

 TMLog("Exit: FreeResources");
 FreeResources();
 TMLog("Exit: FreeResources done");
 Closing=FALSE;
 TMLog("Exit: handler finished");
}
