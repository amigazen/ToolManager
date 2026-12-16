/*
 * soundwindow.c  V2.2 / RAprefs
 *
 * Sound edit window: ReAction GUI (WindowObject + 3 string gadgets + Ok/Cancel).
 * Integrates via SubWindowRAObject and main loop RA_HandleInput path.
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "RAprefsConf.h"

struct SoundNode {
                  struct Node  sn_Node;
                  char        *sn_Command;
                  char        *sn_Port;
                 };

#define G_SOUND_NAME   1
#define G_SOUND_COMM   2
#define G_SOUND_AREXX  3
#define G_SOUND_OK     4
#define G_SOUND_CANCEL 5

/* Gadget vanilla key data */
#define KEY_NAME   0
#define KEY_COMM   1
#define KEY_AREXX  2
#define KEY_OK     3
#define KEY_CANCEL 4
static char KeyArray[KEY_CANCEL+2];

static struct SoundNode *CurrentNode;
static Object *RASoundWindowObj;
static Object *RASoundLayout;
static Object *RASoundNameStrObj;
static Object *RASoundCommStrObj;
static Object *RASoundArexxStrObj;

void InitSoundEditWindow(UWORD left, UWORD fheight)
{
 (void)left;
 (void)fheight;

 /* Init vanilla key array */
 KeyArray[KEY_NAME]    =FindVanillaKey(AppStrings[MSG_WINDOW_NAME_GAD]);
 KeyArray[KEY_COMM]    =FindVanillaKey(AppStrings[MSG_WINDOW_COMMAND_GAD]);
 KeyArray[KEY_AREXX]   =FindVanillaKey(AppStrings[MSG_SOUNDWIN_AREXX_GAD]);
 KeyArray[KEY_OK]      =FindVanillaKey(AppStrings[MSG_WINDOW_OK_GAD]);
 KeyArray[KEY_CANCEL]  =FindVanillaKey(AppStrings[MSG_WINDOW_CANCEL_GAD]);
 KeyArray[KEY_CANCEL+1]='\0';
}

void FreeSoundNode(struct Node *node)
{
 struct SoundNode *sn=(struct SoundNode *) node;
 char *s;

 if (s=sn->sn_Node.ln_Name) free(s);
 if (s=sn->sn_Command) free(s);
 if (s=sn->sn_Port) free(s);
 FreeMem(sn,sizeof(struct SoundNode));
}

struct Node *CopySoundNode(struct Node *node)
{
 struct SoundNode *sn,*orignode=(struct SoundNode *) node;

 if (sn=AllocMem(sizeof(struct SoundNode),MEMF_CLEAR)) {
  if (orignode) {
   if ((!orignode->sn_Node.ln_Name || (sn->sn_Node.ln_Name=strdup(orignode->sn_Node.ln_Name))) &&
       (!orignode->sn_Command || (sn->sn_Command=strdup(orignode->sn_Command))) &&
       (!orignode->sn_Port || (sn->sn_Port=strdup(orignode->sn_Port))))
    return((struct Node *)sn);
  } else {
   if (sn->sn_Node.ln_Name=strdup(AppStrings[MSG_SOUNDWIN_NEWNAME]))
    return((struct Node *)sn);
  }
  FreeSoundNode((struct Node *)sn);
 }
 return(NULL);
}

/* Main loop close callback */
static void CloseRASoundWindow(void)
{
 if (RASoundWindowObj) {
  DisposeObject(RASoundWindowObj);
  RASoundWindowObj=NULL;
 }
 RASoundLayout=NULL;
 RASoundNameStrObj=NULL;
 RASoundCommStrObj=NULL;
 RASoundArexxStrObj=NULL;
}

/* OK gadget function. Empty fields are stored as NULL like the original. */
static void *OKGadgetFunc(void)
{
 char *s;

 /* Free old strings */
 if (s=CurrentNode->sn_Node.ln_Name) free(s);
 CurrentNode->sn_Node.ln_Name=NULL;
 if (s=CurrentNode->sn_Command) free(s);
 CurrentNode->sn_Command=NULL;
 if (s=CurrentNode->sn_Port) free(s);
 CurrentNode->sn_Port=NULL;

 /* Duplicate new strings */
 if (((CurrentNode->sn_Node.ln_Name=DuplicateRAString(RASoundNameStrObj))
       != (char *) -1) &&
     ((CurrentNode->sn_Command=DuplicateRAString(RASoundCommStrObj))
       != (char *) -1) &&
     ((CurrentNode->sn_Port=DuplicateRAString(RASoundArexxStrObj))
       != (char *) -1))
  return((void *)CurrentNode);

 /* Couldn't copy strings: -1 must not reach FreeSoundNode() */
 if (CurrentNode->sn_Node.ln_Name==(char *)-1) CurrentNode->sn_Node.ln_Name=NULL;
 if (CurrentNode->sn_Command==(char *)-1) CurrentNode->sn_Command=NULL;
 if (CurrentNode->sn_Port==(char *)-1) CurrentNode->sn_Port=NULL;
 FreeSoundNode((struct Node *)CurrentNode);
 CurrentNode=NULL;
 return((void *)-1);
}

/* Cancel/close: discard the copied node */
static void *CancelFunc(void)
{
 if (CurrentNode) {
  FreeSoundNode((struct Node *)CurrentNode);
  CurrentNode=NULL;
 }
 return((void *)-1);
}

static BOOL HandleRASoundWindowEvent(Object *windowObj, ULONG result, UWORD code)
{
 (void)code;

 switch (result & WMHI_CLASSMASK) {
  case WMHI_CLOSEWINDOW:
   SubWindowRAReturnData=CancelFunc();
   return(TRUE);

  case WMHI_GADGETUP:
   switch (result & WMHI_GADGETMASK) {
    case G_SOUND_OK:     SubWindowRAReturnData=OKGadgetFunc();
                         return(TRUE);
    case G_SOUND_CANCEL: SubWindowRAReturnData=CancelFunc();
                         return(TRUE);
   }
   break;

  case WMHI_VANILLAKEY:
   switch (MatchVanillaKey((UBYTE)(result & WMHI_KEYMASK),KeyArray)) {
    case KEY_NAME:   ActivateRAGadget(RASoundLayout,windowObj,RASoundNameStrObj);
                     break;
    case KEY_COMM:   ActivateRAGadget(RASoundLayout,windowObj,RASoundCommStrObj);
                     break;
    case KEY_AREXX:  ActivateRAGadget(RASoundLayout,windowObj,RASoundArexxStrObj);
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

BOOL OpenSoundEditWindow(struct Node *node, struct Window *parent)
{
 Object *layout;
 struct Window *w;

 if (RASoundWindowObj) return(FALSE);
 if (!(CurrentNode=(struct SoundNode *)CopySoundNode(node)))
  return(FALSE);

 RASoundLayout=layout=VGroupObject,
  LAYOUT_SpaceOuter,TRUE,
  LAYOUT_SpaceInner,TRUE,
  LAYOUT_BevelStyle,BVS_THIN,
  StartMember,
   RASoundNameStrObj=StringObject,
    GA_ID,G_SOUND_NAME,
    GA_RelVerify,TRUE,
    GA_TabCycle,TRUE,
    STRINGA_TextVal,CurrentNode->sn_Node.ln_Name ? CurrentNode->sn_Node.ln_Name : "",
    STRINGA_MaxChars,SGBUFLEN,
   EndMember,
   MemberLabel(AppStrings[MSG_WINDOW_NAME_GAD]),
  StartMember,
   RASoundCommStrObj=StringObject,
    GA_ID,G_SOUND_COMM,
    GA_RelVerify,TRUE,
    GA_TabCycle,TRUE,
    STRINGA_TextVal,CurrentNode->sn_Command ? CurrentNode->sn_Command : "",
    STRINGA_MaxChars,SGBUFLEN,
   EndMember,
   MemberLabel(AppStrings[MSG_WINDOW_COMMAND_GAD]),
  StartMember,
   RASoundArexxStrObj=StringObject,
    GA_ID,G_SOUND_AREXX,
    GA_RelVerify,TRUE,
    GA_TabCycle,TRUE,
    STRINGA_TextVal,CurrentNode->sn_Port ? CurrentNode->sn_Port : "",
    STRINGA_MaxChars,SGBUFLEN,
   EndMember,
   MemberLabel(AppStrings[MSG_SOUNDWIN_AREXX_GAD]),
  StartHGroup,EvenSized,
   StartMember,ButtonObject,GA_ID,G_SOUND_OK,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_OK_GAD],ButtonEnd,
   StartMember,ButtonObject,GA_ID,G_SOUND_CANCEL,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_CANCEL_GAD],ButtonEnd,
  EndGroup,
 EndGroup;

 if (!layout) {
  RASoundLayout=NULL;
  CancelFunc();
  return(FALSE);
 }

 RASoundWindowObj=WindowObject,
  WA_PubScreen,PublicScreen,
  WA_Flags,WFLG_CLOSEGADGET|WFLG_DRAGBAR|WFLG_DEPTHGADGET|WFLG_RMBTRAP|WFLG_ACTIVATE,
  WA_IDCMP,IDCMP_CLOSEWINDOW|IDCMP_GADGETUP|IDCMP_VANILLAKEY,
  WA_Title,AppStrings[MSG_SOUNDWIN_TITLE],
  WINDOW_RefWindow,parent,
  WINDOW_Position,WPOS_CENTERWINDOW,
  WINDOW_ParentGroup,layout,
 EndWindow;

 if (!RASoundWindowObj) {
  DisposeObject(layout);
  RASoundLayout=NULL;
  CancelFunc();
  return(FALSE);
 }

 if (!(w=(struct Window *)RA_OpenWindow(RASoundWindowObj))) {
  DisposeObject(RASoundWindowObj);
  RASoundWindowObj=NULL;
  RASoundLayout=NULL;
  RASoundNameStrObj=NULL;
  RASoundCommStrObj=NULL;
  RASoundArexxStrObj=NULL;
  CancelFunc();
  return(FALSE);
 }

 CurrentWindow=w;
 SubWindowPort=w->UserPort;
 SubWindowHandler=NULL;
 SubWindowRAObject=RASoundWindowObj;
 SubWindowRAHandler=HandleRASoundWindowEvent;
 SubWindowRACloseFunc=CloseRASoundWindow;

 /* Activate first gadget */
 ActivateRAGadget(RASoundLayout,RASoundWindowObj,RASoundNameStrObj);

 return(TRUE);
}

/* The ReAction sound window is driven by HandleRASoundWindowEvent() */
void *HandleSoundEditWindowIDCMP(struct IntuiMessage *msg)
{
 (void)msg;
 return(NULL);
}

struct Node *ReadSoundNode(UBYTE *buf, ULONG size)
{
 struct SoundNode *sn;
 struct SoundPrefsObject *spo;
 ULONG sbits;
 UBYTE *ptr;

 (void)size;
 spo=(struct SoundPrefsObject *)buf;
 sbits=spo->spo_StringBits;
 ptr=(UBYTE *)&spo[1];

 if (sn=AllocMem(sizeof(struct SoundNode),MEMF_PUBLIC|MEMF_CLEAR)) {
  if ((!(sbits & SOPO_NAME) || (sn->sn_Node.ln_Name=GetConfigStr(&ptr))) &&
      (!(sbits & SOPO_COMMAND) || (sn->sn_Command=GetConfigStr(&ptr))) &&
      (!(sbits & SOPO_PORT) || (sn->sn_Port=GetConfigStr(&ptr))))
   return((struct Node *)sn);
  FreeSoundNode((struct Node *)sn);
 }
 return(NULL);
}

BOOL WriteSoundNode(struct IFFHandle *iff, UBYTE *buf, struct Node *node)
{
 struct SoundNode *sn=(struct SoundNode *) node;
 struct SoundPrefsObject *spo=(struct SoundPrefsObject *) buf;
 ULONG sbits=0;
 UBYTE *ptr=(UBYTE *) &spo[1];

 if (PutConfigStr(sn->sn_Node.ln_Name,&ptr)) sbits|=SOPO_NAME;
 if (PutConfigStr(sn->sn_Command,&ptr)) sbits|=SOPO_COMMAND;
 if (PutConfigStr(sn->sn_Port,&ptr)) sbits|=SOPO_PORT;
 spo->spo_StringBits=sbits;
 sbits=ptr-buf;

 if (PushChunk(iff,0,ID_TMSO,sbits)) return(FALSE);
 if (WriteChunkBytes(iff,buf,sbits)!=sbits) return(FALSE);
 if (PopChunk(iff)) return(FALSE);
 return(TRUE);
}
