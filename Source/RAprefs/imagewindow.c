/*
 * imagewindow.c  V2.2 / RAprefs
 *
 * Image edit window: ReAction GUI (WindowObject + layout + string gadgets +
 * File button + Ok/Cancel). File button opens ASL file requester; icons
 * dropped on the window fill in name and file (AppWindow).
 * Integrates via SubWindowRAObject and main loop RA_HandleInput path.
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "RAprefsConf.h"

struct ImageNode {
                  struct Node  in_Node;
                  char        *in_File;
                 };

#define G_IMAGE_NAME     1
#define G_IMAGE_FILE_BUT 2
#define G_IMAGE_FILE_STR 3
#define G_IMAGE_OK       4
#define G_IMAGE_CANCEL   5

/* Gadget vanilla key data */
#define KEY_NAME   0
#define KEY_FILE   1
#define KEY_OK     2
#define KEY_CANCEL 3
static char KeyArray[KEY_CANCEL+2];

static struct ImageNode *CurrentNode;
static char *DirName=NULL;
static struct Requester DummyReq;
static Object *RAImageWindowObj;
static Object *RAImageLayout;
static Object *RAImageNameStrObj;
static Object *RAImageFileStrObj;
static void *RAImageAppWindow;

void InitImageEditWindow(UWORD left, UWORD fheight)
{
 (void)left;
 (void)fheight;
 InitRequester(&DummyReq);

 /* Init vanilla key array */
 KeyArray[KEY_NAME]    =FindVanillaKey(AppStrings[MSG_WINDOW_NAME_GAD]);
 KeyArray[KEY_FILE]    =FindVanillaKey(AppStrings[MSG_IMAGEWIN_FILE_GAD]);
 KeyArray[KEY_OK]      =FindVanillaKey(AppStrings[MSG_WINDOW_OK_GAD]);
 KeyArray[KEY_CANCEL]  =FindVanillaKey(AppStrings[MSG_WINDOW_CANCEL_GAD]);
 KeyArray[KEY_CANCEL+1]='\0';
}

void FreeImageNode(struct Node *node)
{
 struct ImageNode *in=(struct ImageNode *) node;
 char *s;

 if (s=in->in_Node.ln_Name) free(s);
 if (s=in->in_File) free(s);
 FreeMem(in,sizeof(struct ImageNode));
}

struct Node *CopyImageNode(struct Node *node)
{
 struct ImageNode *in,*orignode=(struct ImageNode *) node;

 if (in=AllocMem(sizeof(struct ImageNode),MEMF_PUBLIC|MEMF_CLEAR)) {
  if (orignode) {
   if ((!orignode->in_Node.ln_Name || (in->in_Node.ln_Name=strdup(orignode->in_Node.ln_Name))) &&
       (!orignode->in_File || (in->in_File=strdup(orignode->in_File))))
    return((struct Node *)in);
  } else {
   if ((in->in_Node.ln_Name=strdup(AppStrings[MSG_IMAGEWIN_NEWNAME])) &&
       (!DirName || (in->in_File=strdup(DirName))))
    return((struct Node *)in);
  }
  FreeImageNode((struct Node *)in);
 }
 return(NULL);
}

struct Node *CreateImageNode(char *name, struct WBArg *wa)
{
 struct ImageNode *in;

 if (in=AllocMem(sizeof(struct ImageNode),MEMF_PUBLIC|MEMF_CLEAR)) {
  char *filebuf;

  if ((in->in_Node.ln_Name=strdup(name)) && (filebuf=malloc(4096))) {
   if (NameFromLock(wa->wa_Lock,filebuf,4096) &&
       AddPart(filebuf,wa->wa_Name,4096) &&
       (in->in_File=strdup(filebuf))) {
    free(filebuf);
    return((struct Node *)in);
   }
   free(filebuf);
  }
  FreeImageNode((struct Node *)in);
 }
 return(NULL);
}

/* Main loop close callback: remove AppWindow and dispose the window.
   The node was already returned to UpdateMainWindow or freed. */
static void CloseRAImageWindow(void)
{
 if (RAImageAppWindow) {
  RemoveAppWindow(RAImageAppWindow);
  RAImageAppWindow=NULL;
 }
 HandleAppMsg=HandleMainWindowAppMsg;
 if (RAImageWindowObj) {
  DisposeObject(RAImageWindowObj);
  RAImageWindowObj=NULL;
 }
 RAImageLayout=NULL;
 RAImageNameStrObj=NULL;
 RAImageFileStrObj=NULL;
}

/* File gadget function */
static void FileGadgetFunc(void)
{
 char *file;
 STRPTR oldFile;

 oldFile=NULL;
 if (RAImageFileStrObj)
  GetAttr(STRINGA_TextVal,RAImageFileStrObj,(ULONG *)&oldFile);
 FileReqParms.frp_OldFile=oldFile ? (char *)oldFile : "";

 if (file=OpenFileRequester(&DummyReq)) {
  char *path;

  /* Set new file string */
  SetRAGadgetAttr(RAImageWindowObj,RAImageFileStrObj,STRINGA_TextVal,
                  (ULONG)file);

  /* Remember drawer as default for new image objects (takes over file) */
  path=FilePart(file);
  if (path!=file) {
   if (DirName) free(DirName);
   DirName=file;
   *path='\0';
  } else
   free(file);

  /* Activate string gadget */
  ActivateRAGadget(RAImageLayout,RAImageWindowObj,RAImageFileStrObj);
 }
}

/* OK gadget function */
static void *OKGadgetFunc(void)
{
 char *s;

 /* Free old strings */
 if (s=CurrentNode->in_Node.ln_Name) free(s);
 CurrentNode->in_Node.ln_Name=NULL;
 if (s=CurrentNode->in_File) free(s);
 CurrentNode->in_File=NULL;

 /* Duplicate new strings */
 if (((CurrentNode->in_Node.ln_Name=DuplicateRAString(RAImageNameStrObj))
       != (char *) -1) &&
     ((CurrentNode->in_File=DuplicateRAString(RAImageFileStrObj))
       != (char *) -1)) {
  ULONG len;

  /* Strip trailing ".info" */
  if ((s=CurrentNode->in_File) && ((len=strlen(s))>=5) &&
      !stricmp(s+len-5,".info"))
   s[len-5]='\0';
  return((void *)CurrentNode);
 }

 /* Couldn't copy strings: -1 must not reach FreeImageNode() */
 if (CurrentNode->in_Node.ln_Name==(char *)-1) CurrentNode->in_Node.ln_Name=NULL;
 if (CurrentNode->in_File==(char *)-1) CurrentNode->in_File=NULL;
 FreeImageNode((struct Node *)CurrentNode);
 CurrentNode=NULL;
 return((void *)-1);
}

/* Cancel/close: discard the copied node */
static void *CancelFunc(void)
{
 if (CurrentNode) {
  FreeImageNode((struct Node *)CurrentNode);
  CurrentNode=NULL;
 }
 return((void *)-1);
}

static BOOL HandleRAImageWindowEvent(Object *windowObj, ULONG result, UWORD code)
{
 (void)code;

 switch (result & WMHI_CLASSMASK) {
  case WMHI_CLOSEWINDOW:
   SubWindowRAReturnData=CancelFunc();
   return(TRUE);

  case WMHI_GADGETUP:
   switch (result & WMHI_GADGETMASK) {
    case G_IMAGE_FILE_BUT: FileGadgetFunc();
                           break;
    case G_IMAGE_OK:       SubWindowRAReturnData=OKGadgetFunc();
                           return(TRUE);
    case G_IMAGE_CANCEL:   SubWindowRAReturnData=CancelFunc();
                           return(TRUE);
   }
   break;

  case WMHI_VANILLAKEY:
   switch (MatchVanillaKey((UBYTE)(result & WMHI_KEYMASK),KeyArray)) {
    case KEY_NAME:   ActivateRAGadget(RAImageLayout,windowObj,RAImageNameStrObj);
                     break;
    case KEY_FILE:   FileGadgetFunc();
                     break;
    case KEY_OK:     SubWindowRAReturnData=OKGadgetFunc();
                     return(TRUE);
    case KEY_CANCEL: SubWindowRAReturnData=CancelFunc();
                     return(TRUE);
   }
   break;
 }
 return(FALSE);
}

BOOL OpenImageEditWindow(struct Node *node, struct Window *parent)
{
 Object *layout;
 struct Window *w;

 if (RAImageWindowObj) return(FALSE);
 if (!(CurrentNode=(struct ImageNode *)CopyImageNode(node)))
  return(FALSE);

 RAImageLayout=layout=VGroupObject,
  LAYOUT_SpaceOuter,TRUE,
  LAYOUT_SpaceInner,TRUE,
  LAYOUT_BevelStyle,BVS_THIN,
  StartMember,
   RAImageNameStrObj=StringObject,
    GA_ID,G_IMAGE_NAME,
    GA_RelVerify,TRUE,
    GA_TabCycle,TRUE,
    STRINGA_TextVal,CurrentNode->in_Node.ln_Name ? CurrentNode->in_Node.ln_Name : "",
    STRINGA_MaxChars,SGBUFLEN,
   EndMember,
   MemberLabel((ULONG)AppStrings[MSG_WINDOW_NAME_GAD]),
  StartMember,
   HGroupObject,
    ButtonObject,GA_ID,G_IMAGE_FILE_BUT,GA_RelVerify,TRUE,GA_Text,(ULONG)AppStrings[MSG_IMAGEWIN_FILE_GAD],ButtonEnd,
    RAImageFileStrObj=StringObject,
     GA_ID,G_IMAGE_FILE_STR,
     GA_RelVerify,TRUE,
     GA_TabCycle,TRUE,
     STRINGA_TextVal,CurrentNode->in_File ? CurrentNode->in_File : "",
     STRINGA_MaxChars,SGBUFLEN,
   EndGroup,
   EndMember,
   MemberLabel((ULONG)AppStrings[MSG_IMAGEWIN_FILE_GAD]),
  StartHGroup,EvenSized,
   StartMember,ButtonObject,GA_ID,G_IMAGE_OK,GA_RelVerify,TRUE,GA_Text,(ULONG)AppStrings[MSG_WINDOW_OK_GAD],ButtonEnd,
   StartMember,ButtonObject,GA_ID,G_IMAGE_CANCEL,GA_RelVerify,TRUE,GA_Text,(ULONG)AppStrings[MSG_WINDOW_CANCEL_GAD],ButtonEnd,
  EndGroup,
 EndGroup;

 if (!layout) {
  RAImageLayout=NULL;
  CancelFunc();
  return(FALSE);
 }

 RAImageWindowObj=WindowObject,
  WA_PubScreen,PublicScreen,
  WA_Flags,WFLG_CLOSEGADGET|WFLG_DRAGBAR|WFLG_DEPTHGADGET|WFLG_RMBTRAP|WFLG_ACTIVATE,
  WA_IDCMP,IDCMP_CLOSEWINDOW|IDCMP_GADGETUP|IDCMP_VANILLAKEY,
  WA_Title,AppStrings[MSG_IMAGEWIN_TITLE],
  WINDOW_RefWindow,parent,
  WINDOW_Position,WPOS_CENTERWINDOW,
  WINDOW_ParentGroup,layout,
 EndWindow;

 if (!RAImageWindowObj) {
  DisposeObject(layout);
  RAImageLayout=NULL;
  CancelFunc();
  return(FALSE);
 }

 if (!(w=(struct Window *)RA_OpenWindow(RAImageWindowObj))) {
  DisposeObject(RAImageWindowObj);
  RAImageWindowObj=NULL;
  RAImageLayout=NULL;
  RAImageNameStrObj=NULL;
  RAImageFileStrObj=NULL;
  CancelFunc();
  return(FALSE);
 }

 CurrentWindow=w;
 SubWindowPort=w->UserPort;
 SubWindowHandler=NULL;
 SubWindowRAObject=RAImageWindowObj;
 SubWindowRAHandler=HandleRAImageWindowEvent;
 SubWindowRACloseFunc=CloseRAImageWindow;

 /* Set up file requester parameters */
 FileReqParms.frp_Window=w;
 FileReqParms.frp_Title=AppStrings[MSG_FILEREQ_TITLE_FILE];
 FileReqParms.frp_OKText=AppStrings[MSG_FILEREQ_OK_GAD];
 FileReqParms.frp_Flags1=FRF_DOPATTERNS;
 FileReqParms.frp_Flags2=0;

 /* Add as AppWindow (fails if the Workbench is NOT running) */
 RAImageAppWindow=NULL;
 if (WorkbenchBase && WBScreen)
  RAImageAppWindow=AddAppWindowA(0,0,w,AppMsgPort,NULL);
 if (RAImageAppWindow)
  HandleAppMsg=HandleImageEditWindowAppMsg;

 /* Activate first gadget */
 ActivateRAGadget(RAImageLayout,RAImageWindowObj,RAImageNameStrObj);

 return(TRUE);
}

/* Handle application messages: icon dropped on the window */
void HandleImageEditWindowAppMsg(struct AppMessage *msg)
{
 struct WBArg *wa;
 char *filebuf;

 if (!RAImageWindowObj) return;

 /* Get first argument */
 if (wa=msg->am_ArgList) {
  if (filebuf=malloc(4096)) {
   /* Build full file name */
   if (NameFromLock(wa->wa_Lock,filebuf,4096) &&
       AddPart(filebuf,wa->wa_Name,4096)) {
    /* Set new gadget values */
    SetRAGadgetAttr(RAImageWindowObj,RAImageNameStrObj,STRINGA_TextVal,
                    (ULONG)wa->wa_Name);
    SetRAGadgetAttr(RAImageWindowObj,RAImageFileStrObj,STRINGA_TextVal,
                    (ULONG)filebuf);
   }
   free(filebuf);
  }
 }
}

/* The ReAction image window is driven by HandleRAImageWindowEvent() */
void *HandleImageEditWindowIDCMP(struct IntuiMessage *msg)
{
 (void)msg;
 return(NULL);
}

struct Node *ReadImageNode(UBYTE *buf, ULONG size)
{
 struct ImageNode *in;
 struct ImagePrefsObject *ipo;
 ULONG sbits;
 UBYTE *ptr;

 (void)size;
 ipo=(struct ImagePrefsObject *)buf;
 sbits=ipo->ipo_StringBits;
 ptr=(UBYTE *)&ipo[1];

 if (in=AllocMem(sizeof(struct ImageNode),MEMF_PUBLIC|MEMF_CLEAR)) {
  if ((!(sbits & IMPO_NAME) || (in->in_Node.ln_Name=GetConfigStr(&ptr))) &&
      (!(sbits & IMPO_FILE) || (in->in_File=GetConfigStr(&ptr))))
   return((struct Node *)in);
  FreeImageNode((struct Node *)in);
 }
 return(NULL);
}

BOOL WriteImageNode(struct IFFHandle *iff, UBYTE *buf, struct Node *node)
{
 struct ImageNode *in=(struct ImageNode *) node;
 struct ImagePrefsObject *ipo=(struct ImagePrefsObject *) buf;
 ULONG sbits=0;
 UBYTE *ptr=(UBYTE *) &ipo[1];

 if (PutConfigStr(in->in_Node.ln_Name,&ptr)) sbits|=IMPO_NAME;
 if (PutConfigStr(in->in_File,&ptr)) sbits|=IMPO_FILE;
 ipo->ipo_StringBits=sbits;
 sbits=ptr-buf;

 if (PushChunk(iff,0,ID_TMIM,sbits)) return(FALSE);
 if (WriteChunkBytes(iff,buf,sbits)!=sbits) return(FALSE);
 if (PopChunk(iff)) return(FALSE);
 return(TRUE);
}
