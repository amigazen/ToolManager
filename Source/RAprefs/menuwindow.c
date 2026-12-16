/*
 * menuwindow.c  V2.2 / RAprefs
 *
 * Menu edit window: ReAction GUI (name string, Exec/Sound buttons with
 * read-only object names, menu title, separator/submenu parent check boxes,
 * parent index, command key, Ok/Cancel). Exec/Sound open the list requester;
 * while it is open this window is disabled and UpdateMenuEditWindow()
 * re-enables it and restores the RA sub-window state.
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "RAprefsConf.h"

struct MenuNode {
                  struct Node  mn_Node;
                  char        *mn_Exec;
                  char        *mn_Sound;
                  char        *mn_Title;      /* V44/V45: menu strip title (NULL = Tools) */
                  char        *mn_CommandKey; /* V44+: shortcut key string */
                  ULONG       mn_Flags;       /* MOPOF_SEPARATOR, MOPOF_SUBMENU_PARENT */
                  LONG        mn_ParentIndex; /* -1 = top under title, else index of parent */
                 };

#define G_MENU_NAME          1
#define G_MENU_EXEC_BUT      2
#define G_MENU_EXEC_TXT      3
#define G_MENU_SOUND_BUT     4
#define G_MENU_SOUND_TXT     5
#define G_MENU_OK            6
#define G_MENU_CANCEL        7
#define G_MENU_TITLE_STR     8
#define G_MENU_SEPARATOR_CHK 9
#define G_MENU_SUBMENU_CHK  10
#define G_MENU_PARENT_INT   11
#define G_MENU_CMDKEY_STR   12

/* IDCMP flags requested from window.class (it adds its own on top) */
#define MENU_IDCMP (IDCMP_CLOSEWINDOW|IDCMP_GADGETUP|IDCMP_VANILLAKEY)

/* Buffer sizes incl. NUL; same limits as the GadTools prefs (63/7 chars) */
#define MENU_TITLE_BUF_LEN  64
#define CMDKEY_BUF_LEN       8

/* Labels for V44/V45 menu options (no locale keys yet, as in GadTools prefs) */
static char label_menu_title[]="Menu title";
static char label_separator[] ="Separator";
static char label_submenu[]   ="Submenu parent";
static char label_parent_idx[]="Parent index";
static char label_cmdkey[]    ="Cmd key";

/* Gadget vanilla key data */
#define KEY_NAME   0
#define KEY_EXEC   1
#define KEY_SOUND  2
#define KEY_OK     3
#define KEY_CANCEL 4
static char KeyArray[KEY_CANCEL+2];

static struct MenuNode *CurrentNode;
static ULONG CurrentGadgetNum;
static BOOL ReqOpen;
static Object *RAMenuWindowObj;
static Object *RAMenuLayout;
static Object *RAMenuNameStrObj;
static Object *RAMenuExecTxtObj;
static Object *RAMenuSoundTxtObj;
static Object *RAMenuTitleStrObj;
static Object *RAMenuSeparatorChkObj;
static Object *RAMenuSubmenuChkObj;
static Object *RAMenuParentIntObj;
static Object *RAMenuCmdkeyStrObj;
static struct Requester DummyReq;

struct IClass *CHECKBOX_GetClass(void);
struct IClass *INTEGER_GetClass(void);

void InitMenuEditWindow(UWORD left, UWORD fheight)
{
 (void)left;
 (void)fheight;

 /* Init vanilla key array */
 KeyArray[KEY_NAME]    =FindVanillaKey(AppStrings[MSG_WINDOW_NAME_GAD]);
 KeyArray[KEY_EXEC]    =FindVanillaKey(AppStrings[MSG_WINDOW_EXEC_GAD]);
 KeyArray[KEY_SOUND]   =FindVanillaKey(AppStrings[MSG_WINDOW_SOUND_GAD]);
 KeyArray[KEY_OK]      =FindVanillaKey(AppStrings[MSG_WINDOW_OK_GAD]);
 KeyArray[KEY_CANCEL]  =FindVanillaKey(AppStrings[MSG_WINDOW_CANCEL_GAD]);
 KeyArray[KEY_CANCEL+1]='\0';

 InitRequester(&DummyReq);
}

void FreeMenuNode(struct Node *node)
{
 struct MenuNode *mn=(struct MenuNode *) node;
 char *s;

 if (s=mn->mn_Node.ln_Name) free(s);
 if (s=mn->mn_Exec) free(s);
 if (s=mn->mn_Sound) free(s);
 if (s=mn->mn_Title) free(s);
 if (s=mn->mn_CommandKey) free(s);
 FreeMem(mn,sizeof(struct MenuNode));
}

struct Node *CopyMenuNode(struct Node *node)
{
 struct MenuNode *mn;
 struct MenuNode *orignode=(struct MenuNode *) node;
 char *dup_title;
 char *dup_cmdkey;

 if (!(mn=AllocMem(sizeof(struct MenuNode),MEMF_PUBLIC|MEMF_CLEAR)))
  return(NULL);
 if (orignode) {
  dup_title=(orignode->mn_Title && *orignode->mn_Title) ?
            strdup(orignode->mn_Title) : NULL;
  dup_cmdkey=(orignode->mn_CommandKey && *orignode->mn_CommandKey) ?
             strdup(orignode->mn_CommandKey) : NULL;
  if ((!orignode->mn_Node.ln_Name || (mn->mn_Node.ln_Name=strdup(orignode->mn_Node.ln_Name))) &&
      (!orignode->mn_Exec || (mn->mn_Exec=strdup(orignode->mn_Exec))) &&
      (!orignode->mn_Sound || (mn->mn_Sound=strdup(orignode->mn_Sound))) &&
      (dup_title || !orignode->mn_Title || !*orignode->mn_Title) &&
      (dup_cmdkey || !orignode->mn_CommandKey || !*orignode->mn_CommandKey)) {
   mn->mn_Title=dup_title;
   mn->mn_CommandKey=dup_cmdkey;
   mn->mn_Flags=orignode->mn_Flags;
   mn->mn_ParentIndex=orignode->mn_ParentIndex;
   return((struct Node *)mn);
  }
  if (dup_title) free(dup_title);
  if (dup_cmdkey) free(dup_cmdkey);
 } else {
  if (mn->mn_Node.ln_Name=strdup(AppStrings[MSG_MENUWIN_NEWNAME])) {
   mn->mn_ParentIndex=-1;
   return((struct Node *)mn);
  }
 }
 FreeMenuNode((struct Node *)mn);
 return(NULL);
}

struct Node *CreateMenuNode(char *name)
{
 struct MenuNode *mn;

 if (!(mn=AllocMem(sizeof(struct MenuNode),MEMF_PUBLIC|MEMF_CLEAR)))
  return(NULL);
 mn->mn_ParentIndex=-1;
 if ((mn->mn_Node.ln_Name=strdup(name)) && (mn->mn_Exec=strdup(name)))
  return((struct Node *)mn);
 FreeMenuNode((struct Node *)mn);
 return(NULL);
}

/* Forget all gadget object pointers (objects belong to the window) */
static void ClearMenuObjects(void)
{
 RAMenuLayout=NULL;
 RAMenuNameStrObj=NULL;
 RAMenuExecTxtObj=NULL;
 RAMenuSoundTxtObj=NULL;
 RAMenuTitleStrObj=NULL;
 RAMenuSeparatorChkObj=NULL;
 RAMenuSubmenuChkObj=NULL;
 RAMenuParentIntObj=NULL;
 RAMenuCmdkeyStrObj=NULL;
}

/* Main loop close callback */
static void CloseRAMenuWindow(void)
{
 if (RAMenuWindowObj) {
  DisposeObject(RAMenuWindowObj);
  RAMenuWindowObj=NULL;
 }
 ClearMenuObjects();
 ReqOpen=FALSE;
}

/* Exec & Sound gadget function */
static void TextButtonGadgetFunc(ULONG gadnum, ULONG listnum)
{
 struct Window *w;

 if (ReqOpen || !(w=GetRAWindow(RAMenuWindowObj))) return;

 /* Save gadget number */
 CurrentGadgetNum=gadnum;

 /* Open list requester */
 if (OpenListRequester(listnum,w)) {
  /* Disable window */
  DisableWindow(w,&DummyReq);

  /* Set update function */
  UpdateWindow=UpdateMenuEditWindow;
  ReqOpen=TRUE;
 }
}

/* OK gadget function */
static void *OKGadgetFunc(void)
{
 char *s;
 char *new_title;
 char *new_cmdkey;
 ULONG sep;
 ULONG sub;
 ULONG parent;

 if (s=CurrentNode->mn_Node.ln_Name) free(s);
 if ((CurrentNode->mn_Node.ln_Name=DuplicateRAString(RAMenuNameStrObj))
      == (char *) -1) {
  CurrentNode->mn_Node.ln_Name=NULL;
  FreeMenuNode((struct Node *)CurrentNode);
  CurrentNode=NULL;
  return((void *)-1);
 }

 /* DuplicateRAString() returns NULL for empty fields */
 new_title=DuplicateRAString(RAMenuTitleStrObj);
 new_cmdkey=DuplicateRAString(RAMenuCmdkeyStrObj);
 if (new_title == (char *) -1 || new_cmdkey == (char *) -1) {
  if (new_title && (new_title != (char *) -1)) free(new_title);
  if (new_cmdkey && (new_cmdkey != (char *) -1)) free(new_cmdkey);
  FreeMenuNode((struct Node *)CurrentNode);
  CurrentNode=NULL;
  return((void *)-1);
 }

 sep=0;
 sub=0;
 parent=(ULONG)-1;
 GetAttr(GA_Selected,RAMenuSeparatorChkObj,&sep);
 GetAttr(GA_Selected,RAMenuSubmenuChkObj,&sub);
 GetAttr(INTEGER_Number,RAMenuParentIntObj,&parent);

 if (CurrentNode->mn_Title) free(CurrentNode->mn_Title);
 if (CurrentNode->mn_CommandKey) free(CurrentNode->mn_CommandKey);
 CurrentNode->mn_Title=new_title;
 CurrentNode->mn_CommandKey=new_cmdkey;
 CurrentNode->mn_ParentIndex=(LONG)parent;
 CurrentNode->mn_Flags=(sep ? MOPOF_SEPARATOR : 0)|
                       (sub ? MOPOF_SUBMENU_PARENT : 0);
 return((void *)CurrentNode);
}

/* Cancel/close: discard the copied node */
static void *CancelFunc(void)
{
 if (CurrentNode) {
  FreeMenuNode((struct Node *)CurrentNode);
  CurrentNode=NULL;
 }
 return((void *)-1);
}

static BOOL HandleRAMenuWindowEvent(Object *windowObj, ULONG result, UWORD code)
{
 (void)code;

 switch (result & WMHI_CLASSMASK) {
  case WMHI_CLOSEWINDOW:
   SubWindowRAReturnData=CancelFunc();
   return(TRUE);

  case WMHI_GADGETUP:
   switch (result & WMHI_GADGETMASK) {
    case G_MENU_EXEC_BUT:  TextButtonGadgetFunc(G_MENU_EXEC_TXT,LISTREQ_EXEC);
                           break;
    case G_MENU_SOUND_BUT: TextButtonGadgetFunc(G_MENU_SOUND_TXT,LISTREQ_SOUND);
                           break;
    case G_MENU_OK:        SubWindowRAReturnData=OKGadgetFunc();
                           return(TRUE);
    case G_MENU_CANCEL:    SubWindowRAReturnData=CancelFunc();
                           return(TRUE);
   }
   break;

  case WMHI_VANILLAKEY:
   switch (MatchVanillaKey((UBYTE)(result & WMHI_KEYMASK),KeyArray)) {
    case KEY_NAME:   ActivateRAGadget(RAMenuLayout,windowObj,RAMenuNameStrObj);
                     break;
    case KEY_EXEC:   TextButtonGadgetFunc(G_MENU_EXEC_TXT,LISTREQ_EXEC);
                     break;
    case KEY_SOUND:  TextButtonGadgetFunc(G_MENU_SOUND_TXT,LISTREQ_SOUND);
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

BOOL OpenMenuEditWindow(struct Node *node, struct Window *parent)
{
 Object *layout;
 struct Window *w;
 char *nameStr;
 char *execStr;
 char *soundStr;
 char *titleStr;
 char *cmdkeyStr;
 ULONG sepChk;
 ULONG subChk;

 if (RAMenuWindowObj) return(FALSE);
 if (!(CurrentNode=(struct MenuNode *)CopyMenuNode(node)))
  return(FALSE);
 nameStr=CurrentNode->mn_Node.ln_Name ? CurrentNode->mn_Node.ln_Name : "";
 execStr=CurrentNode->mn_Exec ? CurrentNode->mn_Exec : "";
 soundStr=CurrentNode->mn_Sound ? CurrentNode->mn_Sound : "";
 titleStr=CurrentNode->mn_Title ? CurrentNode->mn_Title : "";
 cmdkeyStr=CurrentNode->mn_CommandKey ? CurrentNode->mn_CommandKey : "";
 sepChk=(CurrentNode->mn_Flags & MOPOF_SEPARATOR) ? TRUE : FALSE;
 subChk=(CurrentNode->mn_Flags & MOPOF_SUBMENU_PARENT) ? TRUE : FALSE;

 RAMenuLayout=layout=VGroupObject,
  LAYOUT_SpaceOuter,TRUE,
  LAYOUT_SpaceInner,TRUE,
  LAYOUT_BevelStyle,BVS_THIN,
  StartMember,
   RAMenuNameStrObj=StringObject,
    GA_ID,G_MENU_NAME,
    GA_RelVerify,TRUE,
    GA_TabCycle,TRUE,
    STRINGA_TextVal,nameStr,
    STRINGA_MaxChars,SGBUFLEN,
   EndMember,
   MemberLabel(AppStrings[MSG_WINDOW_NAME_GAD]),
  StartMember,
   HGroupObject,
    ButtonObject,GA_ID,G_MENU_EXEC_BUT,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_EXEC_GAD],ButtonEnd,
    RAMenuExecTxtObj=StringObject,
     GA_ID,G_MENU_EXEC_TXT,GA_ReadOnly,TRUE,STRINGA_TextVal,execStr,
     STRINGA_MaxChars,SGBUFLEN,
   EndGroup,
   EndMember,
   MemberLabel(AppStrings[MSG_WINDOW_EXEC_GAD]),
  StartMember,
   HGroupObject,
    ButtonObject,GA_ID,G_MENU_SOUND_BUT,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_SOUND_GAD],ButtonEnd,
    RAMenuSoundTxtObj=StringObject,
     GA_ID,G_MENU_SOUND_TXT,GA_ReadOnly,TRUE,STRINGA_TextVal,soundStr,
     STRINGA_MaxChars,SGBUFLEN,
   EndGroup,
   EndMember,
   MemberLabel(AppStrings[MSG_WINDOW_SOUND_GAD]),
  StartMember,
   RAMenuTitleStrObj=StringObject,
    GA_ID,G_MENU_TITLE_STR,
    GA_RelVerify,TRUE,
    GA_TabCycle,TRUE,
    STRINGA_TextVal,titleStr,
    STRINGA_MaxChars,MENU_TITLE_BUF_LEN,
   EndMember,
   MemberLabel(label_menu_title),
  StartHGroup,EvenSized,
   StartMember,
    RAMenuSeparatorChkObj=CheckBoxObject,
     GA_ID,G_MENU_SEPARATOR_CHK,GA_RelVerify,TRUE,
     GA_Selected,sepChk,GA_Text,label_separator,
    EndMember,
   StartMember,
    RAMenuSubmenuChkObj=CheckBoxObject,
     GA_ID,G_MENU_SUBMENU_CHK,GA_RelVerify,TRUE,
     GA_Selected,subChk,GA_Text,label_submenu,
    EndMember,
  EndGroup,
  StartMember,
   RAMenuParentIntObj=IntegerObject,
    GA_ID,G_MENU_PARENT_INT,
    GA_RelVerify,TRUE,
    GA_TabCycle,TRUE,
    INTEGER_Minimum,-1,
    INTEGER_Maximum,0x7fffffffL,
    INTEGER_Number,CurrentNode->mn_ParentIndex,
    INTEGER_MaxChars,10,
   EndMember,
   MemberLabel(label_parent_idx),
  StartMember,
   RAMenuCmdkeyStrObj=StringObject,
    GA_ID,G_MENU_CMDKEY_STR,
    GA_RelVerify,TRUE,
    GA_TabCycle,TRUE,
    STRINGA_TextVal,cmdkeyStr,
    STRINGA_MaxChars,CMDKEY_BUF_LEN,
   EndMember,
   MemberLabel(label_cmdkey),
  StartHGroup,EvenSized,
   StartMember,ButtonObject,GA_ID,G_MENU_OK,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_OK_GAD],ButtonEnd,
   StartMember,ButtonObject,GA_ID,G_MENU_CANCEL,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_CANCEL_GAD],ButtonEnd,
  EndGroup,
 EndGroup;

 if (!layout) {
  ClearMenuObjects();
  CancelFunc();
  return(FALSE);
 }

 RAMenuWindowObj=WindowObject,
  WA_PubScreen,PublicScreen,
  WA_Flags,WFLG_CLOSEGADGET|WFLG_DRAGBAR|WFLG_DEPTHGADGET|WFLG_RMBTRAP|WFLG_ACTIVATE,
  WA_IDCMP,MENU_IDCMP,
  WA_Title,AppStrings[MSG_MENUWIN_TITLE],
  WINDOW_RefWindow,parent,
  WINDOW_Position,WPOS_CENTERWINDOW,
  WINDOW_ParentGroup,layout,
 EndWindow;

 if (!RAMenuWindowObj) {
  DisposeObject(layout);
  ClearMenuObjects();
  CancelFunc();
  return(FALSE);
 }

 if (!(w=(struct Window *)RA_OpenWindow(RAMenuWindowObj))) {
  DisposeObject(RAMenuWindowObj);
  RAMenuWindowObj=NULL;
  ClearMenuObjects();
  CancelFunc();
  return(FALSE);
 }

 CurrentWindow=w;
 SubWindowPort=w->UserPort;
 SubWindowHandler=NULL;
 SubWindowRAObject=RAMenuWindowObj;
 SubWindowRAHandler=HandleRAMenuWindowEvent;
 SubWindowRACloseFunc=CloseRAMenuWindow;
 ReqOpen=FALSE;

 /* Activate name string gadget */
 ActivateRAGadget(RAMenuLayout,RAMenuWindowObj,RAMenuNameStrObj);

 return(TRUE);
}

/* List requester finished: set object name, re-enable window, restore state */
void UpdateMenuEditWindow(void *data)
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
   if (CurrentGadgetNum==G_MENU_EXEC_TXT) {
    old=CurrentNode->mn_Exec;
    CurrentNode->mn_Exec=new;
    txtObj=RAMenuExecTxtObj;
   } else {
    old=CurrentNode->mn_Sound;
    CurrentNode->mn_Sound=new;
    txtObj=RAMenuSoundTxtObj;
   }
   if (old) free(old);
   SetRAGadgetAttr(RAMenuWindowObj,txtObj,STRINGA_TextVal,
                   (ULONG)(new ? new : ""));
  }
 }

 if (w=GetRAWindow(RAMenuWindowObj)) {
  /* Enable window */
  EnableWindow(w,&DummyReq,MENU_IDCMP);

  SubWindowPort=w->UserPort;
  SubWindowHandler=NULL;
  SubWindowRAObject=RAMenuWindowObj;
  SubWindowRAHandler=HandleRAMenuWindowEvent;
  SubWindowRACloseFunc=CloseRAMenuWindow;
  CurrentWindow=w;
 }

 /* Restore update function pointer */
 UpdateWindow=UpdateMainWindow;
 ReqOpen=FALSE;
}

/* The ReAction menu window is driven by HandleRAMenuWindowEvent() */
void *HandleMenuEditWindowIDCMP(struct IntuiMessage *msg)
{
 (void)msg;
 return(NULL);
}

/* Forwards compatible: old prefs have only name/exec/sound and no extension;
 * mn_Title/mn_CommandKey stay NULL, mn_Flags 0, mn_ParentIndex -1.
 * The extension longwords follow a length byte and may be on an odd address,
 * so they are copied bytewise (a 68000 can't read a LONG from an odd address). */
struct Node *ReadMenuNode(UBYTE *buf, ULONG chunk_size)
{
 struct MenuNode *mn;
 struct MenuPrefsObject *mpo;
 ULONG sbits;
 UBYTE *ptr;
 UBYTE *chunk_start;
 ULONG used;
 UBYTE ext_len;

 if (!(mn=AllocMem(sizeof(struct MenuNode),MEMF_PUBLIC|MEMF_CLEAR)))
  return(NULL);
 mpo=(struct MenuPrefsObject *)buf;
 sbits=mpo->mpo_StringBits;
 ptr=(UBYTE *)&mpo[1];
 chunk_start=(UBYTE *)buf;
 mn->mn_Flags=0;
 mn->mn_ParentIndex=-1;

 if (!(sbits & MOPO_NAME) || (mn->mn_Node.ln_Name=GetConfigStr(&ptr))) {
  if (!(sbits & MOPO_EXEC) || (mn->mn_Exec=GetConfigStr(&ptr))) {
   if (!(sbits & MOPO_SOUND) || (mn->mn_Sound=GetConfigStr(&ptr))) {
    if (!(sbits & MOPO_TITLE) || (mn->mn_Title=GetConfigStr(&ptr))) {
     if (!(sbits & MOPO_CMDKEY) || (mn->mn_CommandKey=GetConfigStr(&ptr))) {
      used=(ULONG)(ptr-chunk_start);
      if (chunk_size>=used+1u) {
       ext_len=*ptr++;
       if (ext_len>=8 && chunk_size>=used+9u) {
        CopyMem(ptr,&mn->mn_Flags,sizeof(ULONG));
        ptr+=4;
        CopyMem(ptr,&mn->mn_ParentIndex,sizeof(LONG));
       }
      }
      return((struct Node *)mn);
     }
    }
   }
  }
 }
 FreeMenuNode((struct Node *)mn);
 return(NULL);
}

BOOL WriteMenuNode(struct IFFHandle *iff, UBYTE *buf, struct Node *node)
{
 struct MenuNode *mn=(struct MenuNode *) node;
 struct MenuPrefsObject *mpo=(struct MenuPrefsObject *) buf;
 ULONG sbits=0;
 UBYTE *ptr=(UBYTE *) &mpo[1];
 ULONG chunk_len;

 if (PutConfigStr(mn->mn_Node.ln_Name,&ptr)) sbits|=MOPO_NAME;
 if (PutConfigStr(mn->mn_Exec,&ptr)) sbits|=MOPO_EXEC;
 if (PutConfigStr(mn->mn_Sound,&ptr)) sbits|=MOPO_SOUND;
 if (mn->mn_Title && *mn->mn_Title && PutConfigStr(mn->mn_Title,&ptr))
  sbits|=MOPO_TITLE;
 if (mn->mn_CommandKey && *mn->mn_CommandKey && PutConfigStr(mn->mn_CommandKey,&ptr))
  sbits|=MOPO_CMDKEY;
 mpo->mpo_StringBits=sbits;

 if (mn->mn_Flags || mn->mn_ParentIndex!=-1) {
  *ptr++=(UBYTE)8;
  CopyMem(&mn->mn_Flags,ptr,sizeof(ULONG));
  ptr+=4;
  CopyMem(&mn->mn_ParentIndex,ptr,sizeof(LONG));
  ptr+=4;
 }
 chunk_len=(ULONG)(ptr-buf);
 if (PushChunk(iff,0,ID_TMMO,chunk_len)) return(FALSE);
 if (WriteChunkBytes(iff,buf,chunk_len)!=chunk_len) return(FALSE);
 if (PopChunk(iff)) return(FALSE);
 return(TRUE);
}
