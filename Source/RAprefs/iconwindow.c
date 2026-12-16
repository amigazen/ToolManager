/*
 * iconwindow.c  V2.2 / RAprefs
 *
 * Icon edit window: ReAction GUI (name, Exec/Image/Sound buttons with
 * read-only object names, X/Y position integers, Position chooser,
 * ShowName check box, Ok/Cancel). Exec/Image/Sound open the list requester;
 * while it is open this window is disabled and UpdateIconEditWindow()
 * re-enables it and restores the RA sub-window state.
 *
 * The Position chooser works like the GadTools cycle gadget: item 0
 * ("Open Position Window...") is shown while the move window is closed,
 * item 1 ("Close Position Window") while it is open. The move window has
 * its own message port (movewindow.c), so it can be opened and closed
 * directly from the event handler.
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "RAprefsConf.h"

struct IconNode {
                 struct Node  in_Node;
                 ULONG        in_Flags;
                 char        *in_Exec;
                 char        *in_Image;
                 char        *in_Sound;
                 LONG         in_XPos;
                 LONG         in_YPos;
                };

#define G_ICON_NAME       1
#define G_ICON_EXEC_BUT   2
#define G_ICON_EXEC_TXT   3
#define G_ICON_IMAGE_BUT  4
#define G_ICON_IMAGE_TXT  5
#define G_ICON_SOUND_BUT  6
#define G_ICON_SOUND_TXT  7
#define G_ICON_XPOS       8
#define G_ICON_YPOS       9
#define G_ICON_POSITION  10
#define G_ICON_SHOWNAME  11
#define G_ICON_OK        12
#define G_ICON_CANCEL    13

/* IDCMP flags requested from window.class (it adds its own on top) */
#define ICON_IDCMP (IDCMP_CLOSEWINDOW|IDCMP_GADGETUP|IDCMP_VANILLAKEY)

/* Gadget vanilla key data */
#define KEY_NAME   0
#define KEY_EXEC   1
#define KEY_IMAGE  2
#define KEY_SOUND  3
#define KEY_XPOS   4
#define KEY_YPOS   5
#define KEY_SHOW   6
#define KEY_OK     7
#define KEY_CANCEL 8
static char KeyArray[KEY_CANCEL+2];

static struct IconNode *CurrentNode;
static ULONG CurrentGadgetNum;
static BOOL ReqOpen;
static struct Requester DummyReq;
static Object *RAIconWindowObj;
static Object *RAIconLayout;
static Object *RAIconNameStrObj;
static Object *RAIconExecTxtObj;
static Object *RAIconImageTxtObj;
static Object *RAIconSoundTxtObj;
static Object *RAIconXIntObj;
static Object *RAIconYIntObj;
static Object *RAIconPosChooserObj;
static Object *RAIconShowNameObj;
static struct List *IconPosChooserLabels;
static STRPTR iconPosLabels[3];

struct IClass *INTEGER_GetClass(void);
struct IClass *CHECKBOX_GetClass(void);

void InitIconEditWindow(UWORD left, UWORD fheight)
{
 (void)left;
 (void)fheight;

 iconPosLabels[0]=AppStrings[MSG_WINDOW_POSITION_OPEN_LABEL];
 iconPosLabels[1]=AppStrings[MSG_WINDOW_POSITION_CLOSE_LABEL];
 iconPosLabels[2]=NULL;
 if (IconPosChooserLabels) FreeChooserLabels(IconPosChooserLabels);
 IconPosChooserLabels=ChooserLabelsA(iconPosLabels);

 /* Init vanilla key array */
 KeyArray[KEY_NAME]    =FindVanillaKey(AppStrings[MSG_WINDOW_NAME_GAD]);
 KeyArray[KEY_EXEC]    =FindVanillaKey(AppStrings[MSG_WINDOW_EXEC_GAD]);
 KeyArray[KEY_IMAGE]   =FindVanillaKey(AppStrings[MSG_WINDOW_IMAGE_GAD]);
 KeyArray[KEY_SOUND]   =FindVanillaKey(AppStrings[MSG_WINDOW_SOUND_GAD]);
 KeyArray[KEY_XPOS]    =FindVanillaKey(AppStrings[MSG_WINDOW_LEFTEDGE_GAD]);
 KeyArray[KEY_YPOS]    =FindVanillaKey(AppStrings[MSG_WINDOW_TOPEDGE_GAD]);
 KeyArray[KEY_SHOW]    =FindVanillaKey(AppStrings[MSG_ICONWIN_SHOWNAME_GAD]);
 KeyArray[KEY_OK]      =FindVanillaKey(AppStrings[MSG_WINDOW_OK_GAD]);
 KeyArray[KEY_CANCEL]  =FindVanillaKey(AppStrings[MSG_WINDOW_CANCEL_GAD]);
 KeyArray[KEY_CANCEL+1]='\0';

 InitRequester(&DummyReq);
}

/* Free chooser labels (program exit) */
void FreeIconEditWindow(void)
{
 if (IconPosChooserLabels) {
  FreeChooserLabels(IconPosChooserLabels);
  IconPosChooserLabels=NULL;
 }
}

void FreeIconNode(struct Node *node)
{
 struct IconNode *in=(struct IconNode *) node;
 char *s;

 if (s=in->in_Node.ln_Name) free(s);
 if (s=in->in_Exec) free(s);
 if (s=in->in_Image) free(s);
 if (s=in->in_Sound) free(s);
 FreeMem(in,sizeof(struct IconNode));
}

struct Node *CopyIconNode(struct Node *node)
{
 struct IconNode *in,*orignode=(struct IconNode *) node;

 if (in=AllocMem(sizeof(struct IconNode),MEMF_PUBLIC|MEMF_CLEAR)) {
  if (orignode) {
   if ((!orignode->in_Node.ln_Name || (in->in_Node.ln_Name=strdup(orignode->in_Node.ln_Name))) &&
       (!orignode->in_Exec || (in->in_Exec=strdup(orignode->in_Exec))) &&
       (!orignode->in_Image || (in->in_Image=strdup(orignode->in_Image))) &&
       (!orignode->in_Sound || (in->in_Sound=strdup(orignode->in_Sound)))) {
    in->in_Flags=orignode->in_Flags;
    in->in_XPos=orignode->in_XPos;
    in->in_YPos=orignode->in_YPos;
    return((struct Node *)in);
   }
  } else {
   if (in->in_Node.ln_Name=strdup(AppStrings[MSG_ICONWIN_NEWNAME])) {
    in->in_Flags=ICPOF_SHOWNAME;
    return((struct Node *)in);
   }
  }
  FreeIconNode((struct Node *)in);
 }
 return(NULL);
}

struct Node *CreateIconNode(char *name)
{
 struct IconNode *in;

 if (in=AllocMem(sizeof(struct IconNode),MEMF_PUBLIC|MEMF_CLEAR)) {
  if ((in->in_Node.ln_Name=strdup(name)) &&
      (in->in_Exec=strdup(name)) &&
      (in->in_Image=strdup(name))) {
   in->in_Flags=ICPOF_SHOWNAME;
   return((struct Node *)in);
  }
  FreeIconNode((struct Node *)in);
 }
 return(NULL);
}

/* Forget all gadget object pointers (objects belong to the window) */
static void ClearIconObjects(void)
{
 RAIconLayout=NULL;
 RAIconNameStrObj=NULL;
 RAIconExecTxtObj=NULL;
 RAIconImageTxtObj=NULL;
 RAIconSoundTxtObj=NULL;
 RAIconXIntObj=NULL;
 RAIconYIntObj=NULL;
 RAIconPosChooserObj=NULL;
 RAIconShowNameObj=NULL;
}

/* Main loop close callback. The move window updates our integer objects,
   so it must be closed before the window object is disposed. */
static void CloseRAIconWindow(void)
{
 if (MoveWindowPtr) CloseMoveWindow();
 if (RAIconWindowObj) {
  DisposeObject(RAIconWindowObj);
  RAIconWindowObj=NULL;
 }
 ClearIconObjects();
 ReqOpen=FALSE;
}

/* Exec, Image & Sound button gadget function */
static void TextButtonGadgetFunc(ULONG gadnum, ULONG listnum)
{
 struct Window *w;

 if (ReqOpen || !(w=GetRAWindow(RAIconWindowObj))) return;

 /* Save gadget number */
 CurrentGadgetNum=gadnum;

 /* Open list requester */
 if (OpenListRequester(listnum,w)) {
  /* Disable window */
  DisableWindow(w,&DummyReq);

  /* Set update function */
  UpdateWindow=UpdateIconEditWindow;
  ReqOpen=TRUE;
 }
}

/* Show the move window state in the Position chooser */
static void SyncPositionChooser(void)
{
 SetRAGadgetAttr(RAIconWindowObj,RAIconPosChooserObj,CHOOSER_Selected,
                 MoveWindowPtr ? 1 : 0);
}

/* Position chooser: open (item 1) or close (item 0) the move window */
static void PositionGadgetFunc(ULONG sel)
{
 struct Window *w;

 if (sel) {
  if (!MoveWindowPtr && (w=GetRAWindow(RAIconWindowObj))) {
   MoveWindowOffX=WBXOffset;
   MoveWindowOffY=WBYOffset;
   OpenMoveWindowRA(w,RAIconXIntObj,RAIconYIntObj);
  }
 } else if (MoveWindowPtr)
  CloseMoveWindow();

 /* Opening may have failed */
 SyncPositionChooser();
}

/* If move window open, move it to the position in the X/Y gadgets */
static void MoveMoveWindow(void)
{
 ULONG x,y;

 if (MoveWindowPtr) {
  x=0;
  y=0;
  GetAttr(INTEGER_Number,RAIconXIntObj,&x);
  GetAttr(INTEGER_Number,RAIconYIntObj,&y);
  MoveMoveWindowTo((LONG)x,(LONG)y);
 }
}

/* OK gadget function */
static void *OKGadgetFunc(void)
{
 char *s;
 ULONG v;

 /* Free old string */
 if (s=CurrentNode->in_Node.ln_Name) free(s);

 /* Duplicate new string */
 if ((CurrentNode->in_Node.ln_Name=DuplicateRAString(RAIconNameStrObj))
      != (char *) -1) {
  /* Copy integer gadget values */
  v=0;
  GetAttr(INTEGER_Number,RAIconXIntObj,&v);
  CurrentNode->in_XPos=(LONG)v;
  v=0;
  GetAttr(INTEGER_Number,RAIconYIntObj,&v);
  CurrentNode->in_YPos=(LONG)v;

  /* Show name flag is tracked in CurrentNode by the handler */
  return((void *)CurrentNode);
 }

 /* Couldn't copy string */
 CurrentNode->in_Node.ln_Name=NULL;
 FreeIconNode((struct Node *)CurrentNode);
 CurrentNode=NULL;
 return((void *)-1);
}

/* Cancel/close: discard the copied node */
static void *CancelFunc(void)
{
 if (CurrentNode) {
  FreeIconNode((struct Node *)CurrentNode);
  CurrentNode=NULL;
 }
 return((void *)-1);
}

static BOOL HandleRAIconWindowEvent(Object *windowObj, ULONG result, UWORD code)
{
 ULONG v;

 switch (result & WMHI_CLASSMASK) {
  case WMHI_CLOSEWINDOW:
   SubWindowRAReturnData=CancelFunc();
   return(TRUE);

  case WMHI_GADGETUP:
   switch (result & WMHI_GADGETMASK) {
    case G_ICON_EXEC_BUT:  TextButtonGadgetFunc(G_ICON_EXEC_TXT,LISTREQ_EXEC);
                           break;
    case G_ICON_IMAGE_BUT: TextButtonGadgetFunc(G_ICON_IMAGE_TXT,LISTREQ_IMAGE);
                           break;
    case G_ICON_SOUND_BUT: TextButtonGadgetFunc(G_ICON_SOUND_TXT,LISTREQ_SOUND);
                           break;
    case G_ICON_XPOS:
    case G_ICON_YPOS:      MoveMoveWindow();
                           break;
    case G_ICON_POSITION:  v=code;
                           GetAttr(CHOOSER_Selected,RAIconPosChooserObj,&v);
                           PositionGadgetFunc(v);
                           break;
    case G_ICON_SHOWNAME:  v=0;
                           GetAttr(GA_Selected,RAIconShowNameObj,&v);
                           if (v) CurrentNode->in_Flags|=ICPOF_SHOWNAME;
                           else   CurrentNode->in_Flags&=~ICPOF_SHOWNAME;
                           break;
    case G_ICON_OK:        SubWindowRAReturnData=OKGadgetFunc();
                           return(TRUE);
    case G_ICON_CANCEL:    SubWindowRAReturnData=CancelFunc();
                           return(TRUE);
   }
   break;

  case WMHI_VANILLAKEY:
   switch (MatchVanillaKey((UBYTE)(result & WMHI_KEYMASK),KeyArray)) {
    case KEY_NAME:   ActivateRAGadget(RAIconLayout,windowObj,RAIconNameStrObj);
                     break;
    case KEY_EXEC:   TextButtonGadgetFunc(G_ICON_EXEC_TXT,LISTREQ_EXEC);
                     break;
    case KEY_IMAGE:  TextButtonGadgetFunc(G_ICON_IMAGE_TXT,LISTREQ_IMAGE);
                     break;
    case KEY_SOUND:  TextButtonGadgetFunc(G_ICON_SOUND_TXT,LISTREQ_SOUND);
                     break;
    case KEY_XPOS:   ActivateRAGadget(RAIconLayout,windowObj,RAIconXIntObj);
                     break;
    case KEY_YPOS:   ActivateRAGadget(RAIconLayout,windowObj,RAIconYIntObj);
                     break;
    case KEY_SHOW:   /* Toggle flag */
                     CurrentNode->in_Flags^=ICPOF_SHOWNAME;
                     SetRAGadgetAttr(windowObj,RAIconShowNameObj,GA_Selected,
                      (CurrentNode->in_Flags & ICPOF_SHOWNAME) ? TRUE : FALSE);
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

BOOL OpenIconEditWindow(struct Node *node, struct Window *parent)
{
 Object *layout;
 struct Window *w;
 char *nameStr;
 char *execStr;
 char *imageStr;
 char *soundStr;

 if (RAIconWindowObj || !IconPosChooserLabels) return(FALSE);
 if (!(CurrentNode=(struct IconNode *)CopyIconNode(node)))
  return(FALSE);
 nameStr=CurrentNode->in_Node.ln_Name ? CurrentNode->in_Node.ln_Name : "";
 execStr=CurrentNode->in_Exec ? CurrentNode->in_Exec : "";
 imageStr=CurrentNode->in_Image ? CurrentNode->in_Image : "";
 soundStr=CurrentNode->in_Sound ? CurrentNode->in_Sound : "";

 RAIconLayout=layout=VGroupObject,
  LAYOUT_SpaceOuter,TRUE,
  LAYOUT_SpaceInner,TRUE,
  LAYOUT_BevelStyle,BVS_THIN,
  StartMember,RAIconNameStrObj=StringObject,
   GA_ID,G_ICON_NAME,GA_RelVerify,TRUE,GA_TabCycle,TRUE,STRINGA_TextVal,nameStr,STRINGA_MaxChars,SGBUFLEN,
  EndMember,MemberLabel(AppStrings[MSG_WINDOW_NAME_GAD]),
  StartMember,HGroupObject,
   ButtonObject,GA_ID,G_ICON_EXEC_BUT,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_EXEC_GAD],ButtonEnd,
   RAIconExecTxtObj=StringObject,GA_ID,G_ICON_EXEC_TXT,GA_ReadOnly,TRUE,STRINGA_TextVal,execStr,STRINGA_MaxChars,SGBUFLEN,
  EndGroup,EndMember,MemberLabel(AppStrings[MSG_WINDOW_EXEC_GAD]),
  StartMember,HGroupObject,
   ButtonObject,GA_ID,G_ICON_IMAGE_BUT,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_IMAGE_GAD],ButtonEnd,
   RAIconImageTxtObj=StringObject,GA_ID,G_ICON_IMAGE_TXT,GA_ReadOnly,TRUE,STRINGA_TextVal,imageStr,STRINGA_MaxChars,SGBUFLEN,
  EndGroup,EndMember,MemberLabel(AppStrings[MSG_WINDOW_IMAGE_GAD]),
  StartMember,HGroupObject,
   ButtonObject,GA_ID,G_ICON_SOUND_BUT,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_SOUND_GAD],ButtonEnd,
   RAIconSoundTxtObj=StringObject,GA_ID,G_ICON_SOUND_TXT,GA_ReadOnly,TRUE,STRINGA_TextVal,soundStr,STRINGA_MaxChars,SGBUFLEN,
  EndGroup,EndMember,MemberLabel(AppStrings[MSG_WINDOW_SOUND_GAD]),
  StartMember,RAIconXIntObj=IntegerObject,
   GA_ID,G_ICON_XPOS,GA_RelVerify,TRUE,GA_TabCycle,TRUE,
   INTEGER_Minimum,-0x7fffffffL,INTEGER_Maximum,0x7fffffffL,
   INTEGER_Number,CurrentNode->in_XPos,INTEGER_MaxChars,10,
  EndMember,MemberLabel(AppStrings[MSG_WINDOW_LEFTEDGE_GAD]),
  StartMember,RAIconYIntObj=IntegerObject,
   GA_ID,G_ICON_YPOS,GA_RelVerify,TRUE,GA_TabCycle,TRUE,
   INTEGER_Minimum,-0x7fffffffL,INTEGER_Maximum,0x7fffffffL,
   INTEGER_Number,CurrentNode->in_YPos,INTEGER_MaxChars,10,
  EndMember,MemberLabel(AppStrings[MSG_WINDOW_TOPEDGE_GAD]),
  StartMember,RAIconPosChooserObj=ChooserObject,
   GA_ID,G_ICON_POSITION,GA_RelVerify,TRUE,CHOOSER_PopUp,TRUE,CHOOSER_Labels,IconPosChooserLabels,CHOOSER_Selected,0,
  EndMember,
  StartMember,RAIconShowNameObj=CheckBoxObject,
   GA_ID,G_ICON_SHOWNAME,GA_RelVerify,TRUE,GA_Selected,(CurrentNode->in_Flags & ICPOF_SHOWNAME) ? TRUE : FALSE,GA_Text,AppStrings[MSG_ICONWIN_SHOWNAME_GAD],
  EndMember,
  StartHGroup,EvenSized,
   StartMember,ButtonObject,GA_ID,G_ICON_OK,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_OK_GAD],ButtonEnd,
   StartMember,ButtonObject,GA_ID,G_ICON_CANCEL,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_CANCEL_GAD],ButtonEnd,
  EndGroup,
 EndGroup;

 if (!layout) {
  ClearIconObjects();
  CancelFunc();
  return(FALSE);
 }

 RAIconWindowObj=WindowObject,
  WA_PubScreen,PublicScreen,
  WA_Flags,WFLG_CLOSEGADGET|WFLG_DRAGBAR|WFLG_DEPTHGADGET|WFLG_RMBTRAP|WFLG_ACTIVATE,
  WA_IDCMP,ICON_IDCMP,
  WA_Title,AppStrings[MSG_ICONWIN_TITLE],
  WINDOW_RefWindow,parent,
  WINDOW_Position,WPOS_CENTERWINDOW,
  WINDOW_ParentGroup,layout,
 EndWindow;

 if (!RAIconWindowObj) {
  DisposeObject(layout);
  ClearIconObjects();
  CancelFunc();
  return(FALSE);
 }

 if (!(w=(struct Window *)RA_OpenWindow(RAIconWindowObj))) {
  DisposeObject(RAIconWindowObj);
  RAIconWindowObj=NULL;
  ClearIconObjects();
  CancelFunc();
  return(FALSE);
 }

 CurrentWindow=w;
 SubWindowPort=w->UserPort;
 SubWindowHandler=NULL;
 SubWindowRAObject=RAIconWindowObj;
 SubWindowRAHandler=HandleRAIconWindowEvent;
 SubWindowRACloseFunc=CloseRAIconWindow;
 ReqOpen=FALSE;

 /* Activate name string gadget */
 ActivateRAGadget(RAIconLayout,RAIconWindowObj,RAIconNameStrObj);

 return(TRUE);
}

/* List requester finished: set object name, re-enable window, restore state */
void UpdateIconEditWindow(void *data)
{
 struct Window *w;
 char *new;
 char *old;
 Object *txtObj;

 /* Got data? */
 if (data != LREQRET_CANCEL) {
  /* Selected something? */
  new=(data == LREQRET_NOSELECT) ? NULL : ((struct Node *)data)->ln_Name;

  /* Duplicate name */
  if (!new || (new=strdup(new))) {
   switch (CurrentGadgetNum) {
    case G_ICON_EXEC_TXT:  old=CurrentNode->in_Exec;
                           CurrentNode->in_Exec=new;
                           txtObj=RAIconExecTxtObj;
                           break;
    case G_ICON_IMAGE_TXT: old=CurrentNode->in_Image;
                           CurrentNode->in_Image=new;
                           txtObj=RAIconImageTxtObj;
                           break;
    default:               old=CurrentNode->in_Sound;
                           CurrentNode->in_Sound=new;
                           txtObj=RAIconSoundTxtObj;
                           break;
   }
   if (old) free(old);
   SetRAGadgetAttr(RAIconWindowObj,txtObj,STRINGA_TextVal,
                   (ULONG)(new ? new : ""));
  }
 }

 if (w=GetRAWindow(RAIconWindowObj)) {
  /* Enable window */
  EnableWindow(w,&DummyReq,ICON_IDCMP);

  SubWindowPort=w->UserPort;
  SubWindowHandler=NULL;
  SubWindowRAObject=RAIconWindowObj;
  SubWindowRAHandler=HandleRAIconWindowEvent;
  SubWindowRACloseFunc=CloseRAIconWindow;
  CurrentWindow=w;
 }

 /* Restore update function pointer */
 UpdateWindow=UpdateMainWindow;
 ReqOpen=FALSE;
}

/* The ReAction icon window is driven by HandleRAIconWindowEvent() */
void *HandleIconEditWindowIDCMP(struct IntuiMessage *msg)
{
 (void)msg;
 return(NULL);
}

struct Node *ReadIconNode(UBYTE *buf, ULONG size)
{
 struct IconNode *in;
 struct IconPrefsObject *ipo;
 ULONG sbits;
 UBYTE *ptr;

 (void)size;
 ipo=(struct IconPrefsObject *)buf;
 sbits=ipo->ipo_StringBits;
 ptr=(UBYTE *)&ipo[1];

 if (in=AllocMem(sizeof(struct IconNode),MEMF_PUBLIC|MEMF_CLEAR)) {
  if ((!(sbits & ICPO_NAME) || (in->in_Node.ln_Name=GetConfigStr(&ptr))) &&
      (!(sbits & ICPO_EXEC) || (in->in_Exec=GetConfigStr(&ptr))) &&
      (!(sbits & ICPO_IMAGE) || (in->in_Image=GetConfigStr(&ptr))) &&
      (!(sbits & ICPO_SOUND) || (in->in_Sound=GetConfigStr(&ptr)))) {
   in->in_Flags=ipo->ipo_Flags;
   in->in_XPos=ipo->ipo_XPos;
   in->in_YPos=ipo->ipo_YPos;
   return((struct Node *)in);
  }
  FreeIconNode((struct Node *)in);
 }
 return(NULL);
}

BOOL WriteIconNode(struct IFFHandle *iff, UBYTE *buf, struct Node *node)
{
 struct IconNode *in=(struct IconNode *) node;
 struct IconPrefsObject *ipo=(struct IconPrefsObject *) buf;
 ULONG sbits=0;
 UBYTE *ptr=(UBYTE *) &ipo[1];

 if (PutConfigStr(in->in_Node.ln_Name,&ptr)) sbits|=ICPO_NAME;
 if (PutConfigStr(in->in_Exec,&ptr)) sbits|=ICPO_EXEC;
 if (PutConfigStr(in->in_Image,&ptr)) sbits|=ICPO_IMAGE;
 if (PutConfigStr(in->in_Sound,&ptr)) sbits|=ICPO_SOUND;
 ipo->ipo_StringBits=sbits;
 ipo->ipo_Flags=in->in_Flags;
 ipo->ipo_XPos=in->in_XPos;
 ipo->ipo_YPos=in->in_YPos;
 sbits=ptr-buf;

 if (PushChunk(iff,0,ID_TMIC,sbits)) return(FALSE);
 if (WriteChunkBytes(iff,buf,sbits)!=sbits) return(FALSE);
 if (PopChunk(iff)) return(FALSE);
 return(TRUE);
}
