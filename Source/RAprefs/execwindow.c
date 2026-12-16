/*
 * execwindow.c  V2.2 / RAprefs
 *
 * Exec edit window: ReAction GUI (name, exec type chooser, command/hotkey/
 * stack/priority/delay, curdir/path/output/pubscreen buttons+strings,
 * args/tofront checkboxes, Ok/Cancel). Uses the shared ASL file requester
 * and the list requester (dock/public screen). While the list requester is
 * open this window is disabled; UpdateExecEditWindow() re-enables it and
 * restores the RA sub-window state.
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "RAprefsConf.h"

struct IClass *INTEGER_GetClass(void);
struct IClass *CHECKBOX_GetClass(void);

struct ExecNode {
                 struct Node  en_Node;
                 ULONG        en_Flags;
                 UWORD        en_ExecType;
                 WORD         en_Priority;
                 LONG         en_Delay;
                 ULONG        en_Stack;
                 char        *en_Command;
                 char        *en_CurrentDir;
                 char        *en_HotKey;
                 char        *en_Output;
                 char        *en_Path;
                 char        *en_PubScreen;
                };

#define G_EXEC_NAME        1
#define G_EXEC_TYPE        2
#define G_EXEC_CMD_BUT     3
#define G_EXEC_CMD_STR     4
#define G_EXEC_HOTKEY      5
#define G_EXEC_STACK       6
#define G_EXEC_PRIO        7
#define G_EXEC_DELAY       8
#define G_EXEC_CURDIR_BUT  9
#define G_EXEC_CURDIR_STR 10
#define G_EXEC_PATH_BUT   11
#define G_EXEC_PATH_STR   12
#define G_EXEC_OUTPUT_BUT 13
#define G_EXEC_OUTPUT_STR 14
#define G_EXEC_PSCREEN_BUT 15
#define G_EXEC_PSCREEN_STR 16
#define G_EXEC_ARGS       17
#define G_EXEC_TOFRONT    18
#define G_EXEC_OK         19
#define G_EXEC_CANCEL     20

/* IDCMP flags requested from window.class (it adds its own on top) */
#define EXEC_IDCMP (IDCMP_CLOSEWINDOW|IDCMP_GADGETUP|IDCMP_VANILLAKEY)

/* Gadget vanilla key data */
#define KEY_NAME     0
#define KEY_TYPE     1
#define KEY_COMMAND  2
#define KEY_HOTKEY   3
#define KEY_STACK    4
#define KEY_PRIO     5
#define KEY_DELAY    6
#define KEY_CURDIR   7
#define KEY_PATH     8
#define KEY_OUTPUT   9
#define KEY_PSCREEN 10
#define KEY_ARGS    11
#define KEY_FRONT   12
#define KEY_OK      13
#define KEY_CANCEL  14
static char KeyArray[KEY_CANCEL+2];

static struct ExecNode *CurrentNode;
static ULONG CurrentGadgetNum;
static BOOL ReqOpen;
static Object *RAExecWindowObj;
static Object *RAExecLayout;
static Object *RAExecNameStrObj;
static Object *RAExecTypeChooserObj;
static Object *RAExecCmdStrObj;
static Object *RAExecHotkeyStrObj;
static Object *RAExecStackObj;
static Object *RAExecPrioObj;
static Object *RAExecDelayObj;
static Object *RAExecCurdirStrObj;
static Object *RAExecPathStrObj;
static Object *RAExecOutputStrObj;
static Object *RAExecPscreenStrObj;
static Object *RAExecArgsObj;
static Object *RAExecToFrontObj;
static void *RAExecAppWindow;
static struct Requester DummyReq;
static struct List *ExecTypeChooserLabels;
static STRPTR execTypeLabels[TMET_Network+2];

/* Activate one of our gadgets */
static void MyActivateGadget(Object *gad)
{
 ActivateRAGadget(RAExecLayout,RAExecWindowObj,gad);
}

/* Current contents of a string gadget ("" if none) */
static char *GetStringContents(Object *strObj)
{
 STRPTR p;

 p=NULL;
 if (strObj) GetAttr(STRINGA_TextVal,strObj,(ULONG *)&p);
 return(p ? (char *)p : "");
}

/* Open the list requester (dock or public screen) for a string gadget */
static void OpenExecListRequester(ULONG type, ULONG gadnum)
{
 struct Window *w;

 if (ReqOpen || !(w=GetRAWindow(RAExecWindowObj))) return;

 if (OpenListRequester(type,w)) {
  /* Disable window */
  DisableWindow(w,&DummyReq);

  /* Save gadget number */
  CurrentGadgetNum=gadnum;

  /* Set update function */
  UpdateWindow=UpdateExecEditWindow;
  ReqOpen=TRUE;
 }
}

/* Command gadget function */
static void CommandGadgetFunc(void)
{
 char *file;

 /* Dock exec type? */
 if (CurrentNode->en_ExecType==TMET_Dock) {
  /* Yes. Open list requester */
  OpenExecListRequester(LISTREQ_DOCK,G_EXEC_CMD_STR);
  return;
 }

 /* No. Set file requester parameters */
 FileReqParms.frp_Title=AppStrings[MSG_FILEREQ_TITLE_FILE];
 FileReqParms.frp_Flags2=FRF_REJECTICONS;
 FileReqParms.frp_OldFile=GetStringContents(RAExecCmdStrObj);

 /* Open file requester */
 if (file=OpenFileRequester(&DummyReq)) {
  SetRAGadgetAttr(RAExecWindowObj,RAExecCmdStrObj,STRINGA_TextVal,
                  (ULONG)file);
  free(file);
 }

 /* Activate command string gadget */
 MyActivateGadget(RAExecCmdStrObj);
}

/* Current directory gadget function */
static void CurDirGadgetFunc(void)
{
 char *file;

 FileReqParms.frp_Title=AppStrings[MSG_FILEREQ_TITLE_DRAWER];
 FileReqParms.frp_Flags2=FRF_DRAWERSONLY|FRF_REJECTICONS;
 FileReqParms.frp_OldFile=GetStringContents(RAExecCurdirStrObj);

 if (file=OpenFileRequester(&DummyReq)) {
  SetRAGadgetAttr(RAExecWindowObj,RAExecCurdirStrObj,STRINGA_TextVal,
                  (ULONG)file);
  free(file);
 }

 MyActivateGadget(RAExecCurdirStrObj);
}

/* Path gadget function: append selected drawer to the path list */
static void PathGadgetFunc(void)
{
 char *file;

 FileReqParms.frp_Title=AppStrings[MSG_FILEREQ_TITLE_DRAWER];
 FileReqParms.frp_Flags2=FRF_DRAWERSONLY|FRF_REJECTICONS;
 FileReqParms.frp_OldFile="";

 if (file=OpenFileRequester(&DummyReq)) {
  char *oldpath,*path;
  ULONG len;

  oldpath=GetStringContents(RAExecPathStrObj);
  len=strlen(oldpath);

  /* Alloc memory for new path string */
  if (path=malloc(len+strlen(file)+2)) {
   /* Build new path string. Got old path? */
   if (len) {
    strcpy(path,oldpath);
    path[len]=';';
    strcpy(path+len+1,file);
   } else
    strcpy(path,file);

   SetRAGadgetAttr(RAExecWindowObj,RAExecPathStrObj,STRINGA_TextVal,
                   (ULONG)path);
   free(path);
  }
  free(file);
 }

 MyActivateGadget(RAExecPathStrObj);
}

/* Output gadget function */
static void OutputGadgetFunc(void)
{
 char *file;

 FileReqParms.frp_Title=AppStrings[MSG_FILEREQ_TITLE_FILE];
 FileReqParms.frp_Flags2=FRF_REJECTICONS;
 FileReqParms.frp_OldFile=GetStringContents(RAExecOutputStrObj);

 if (file=OpenFileRequester(&DummyReq)) {
  SetRAGadgetAttr(RAExecWindowObj,RAExecOutputStrObj,STRINGA_TextVal,
                  (ULONG)file);
  free(file);
 }

 MyActivateGadget(RAExecOutputStrObj);
}

void InitExecEditWindow(UWORD left, UWORD fheight)
{
 (void)left;
 (void)fheight;

 /* Exec type labels are not localised (same as the GadTools prefs) */
 execTypeLabels[TMET_CLI]    ="CLI";
 execTypeLabels[TMET_WB]     ="WB";
 execTypeLabels[TMET_ARexx]  ="ARexx";
 execTypeLabels[TMET_Dock]   ="Dock";
 execTypeLabels[TMET_HotKey] ="Hot Key";
 execTypeLabels[TMET_Network]="Network";
 execTypeLabels[TMET_Network+1]=NULL;
 if (ExecTypeChooserLabels) FreeChooserLabels(ExecTypeChooserLabels);
 ExecTypeChooserLabels=ChooserLabelsA(execTypeLabels);

 /* Init vanilla key array */
 KeyArray[KEY_NAME]   =FindVanillaKey(AppStrings[MSG_WINDOW_NAME_GAD]);
 KeyArray[KEY_TYPE]   =FindVanillaKey(AppStrings[MSG_EXECWIN_EXECTYPE_GAD]);
 KeyArray[KEY_COMMAND]=FindVanillaKey(AppStrings[MSG_WINDOW_COMMAND_GAD]);
 KeyArray[KEY_HOTKEY] =FindVanillaKey(AppStrings[MSG_WINDOW_HOTKEY_GAD]);
 KeyArray[KEY_STACK]  =FindVanillaKey(AppStrings[MSG_EXECWIN_STACK_GAD]);
 KeyArray[KEY_PRIO]   =FindVanillaKey(AppStrings[MSG_EXECWIN_PRIORITY_GAD]);
 KeyArray[KEY_DELAY]  =FindVanillaKey(AppStrings[MSG_EXECWIN_DELAY_GAD]);
 KeyArray[KEY_CURDIR] =FindVanillaKey(AppStrings[MSG_EXECWIN_CURRENTDIR_GAD]);
 KeyArray[KEY_PATH]   =FindVanillaKey(AppStrings[MSG_EXECWIN_PATH_GAD]);
 KeyArray[KEY_OUTPUT] =FindVanillaKey(AppStrings[MSG_EXECWIN_OUTPUT_GAD]);
 KeyArray[KEY_PSCREEN]=FindVanillaKey(AppStrings[MSG_WINDOW_PUBSCREEN_GAD]);
 KeyArray[KEY_ARGS]   =FindVanillaKey(AppStrings[MSG_EXECWIN_ARGUMENTS_GAD]);
 KeyArray[KEY_FRONT]  =FindVanillaKey(AppStrings[MSG_EXECWIN_TOFRONT_GAD]);
 KeyArray[KEY_OK]     =FindVanillaKey(AppStrings[MSG_WINDOW_OK_GAD]);
 KeyArray[KEY_CANCEL] =FindVanillaKey(AppStrings[MSG_WINDOW_CANCEL_GAD]);
 KeyArray[KEY_CANCEL+1]='\0';

 InitRequester(&DummyReq);
}

/* Free chooser labels (program exit) */
void FreeExecEditWindow(void)
{
 if (ExecTypeChooserLabels) {
  FreeChooserLabels(ExecTypeChooserLabels);
  ExecTypeChooserLabels=NULL;
 }
}

void FreeExecNode(struct Node *node)
{
 struct ExecNode *en=(struct ExecNode *) node;
 char *s;

 if (s=en->en_Node.ln_Name) free(s);
 if (s=en->en_Command) free(s);
 if (s=en->en_CurrentDir) free(s);
 if (s=en->en_HotKey) free(s);
 if (s=en->en_Output) free(s);
 if (s=en->en_Path) free(s);
 if (s=en->en_PubScreen) free(s);
 FreeMem(en,sizeof(struct ExecNode));
}

struct Node *CopyExecNode(struct Node *node)
{
 struct ExecNode *en,*orignode=(struct ExecNode *) node;

 if (en=AllocMem(sizeof(struct ExecNode),MEMF_PUBLIC|MEMF_CLEAR)) {
  if (orignode) {
   if ((!orignode->en_Node.ln_Name || (en->en_Node.ln_Name=strdup(orignode->en_Node.ln_Name))) &&
       (!orignode->en_Command || (en->en_Command=strdup(orignode->en_Command))) &&
       (!orignode->en_CurrentDir || (en->en_CurrentDir=strdup(orignode->en_CurrentDir))) &&
       (!orignode->en_HotKey || (en->en_HotKey=strdup(orignode->en_HotKey))) &&
       (!orignode->en_Output || (en->en_Output=strdup(orignode->en_Output))) &&
       (!orignode->en_Path || (en->en_Path=strdup(orignode->en_Path))) &&
       (!orignode->en_PubScreen || (en->en_PubScreen=strdup(orignode->en_PubScreen)))) {
    en->en_ExecType=orignode->en_ExecType;
    en->en_Flags=orignode->en_Flags;
    en->en_Stack=orignode->en_Stack;
    en->en_Priority=orignode->en_Priority;
    en->en_Delay=orignode->en_Delay;
    return((struct Node *)en);
   }
  } else {
   if (en->en_Node.ln_Name=strdup(AppStrings[MSG_EXECWIN_NEWNAME])) {
    en->en_Flags=EXPOF_ARGS;
    en->en_Stack=4096;
    return((struct Node *)en);
   }
  }
  FreeExecNode((struct Node *)en);
 }
 return(NULL);
}

struct Node *CreateExecNode(char *name, struct WBArg *wa)
{
 struct ExecNode *en;
 char *dirbuf;

 if (!(en=AllocMem(sizeof(struct ExecNode),MEMF_PUBLIC|MEMF_CLEAR)))
  return(NULL);
 if ((en->en_Node.ln_Name=strdup(name)) && (en->en_Command=strdup(wa->wa_Name)) &&
     (dirbuf=malloc(4096))) {
  if (NameFromLock(wa->wa_Lock,dirbuf,4096) && (en->en_CurrentDir=strdup(dirbuf))) {
   en->en_ExecType=TMET_WB;
   en->en_Flags=EXPOF_ARGS;
   en->en_Stack=4096;
   free(dirbuf);
   return((struct Node *)en);
  }
  free(dirbuf);
 }
 FreeExecNode((struct Node *)en);
 return(NULL);
}

/* Forget all gadget object pointers (objects belong to the window) */
static void ClearExecObjects(void)
{
 RAExecLayout=NULL;
 RAExecNameStrObj=NULL;
 RAExecTypeChooserObj=NULL;
 RAExecCmdStrObj=NULL;
 RAExecHotkeyStrObj=NULL;
 RAExecStackObj=NULL;
 RAExecPrioObj=NULL;
 RAExecDelayObj=NULL;
 RAExecCurdirStrObj=NULL;
 RAExecPathStrObj=NULL;
 RAExecOutputStrObj=NULL;
 RAExecPscreenStrObj=NULL;
 RAExecArgsObj=NULL;
 RAExecToFrontObj=NULL;
}

/* Main loop close callback: remove AppWindow and dispose the window */
static void CloseRAExecWindow(void)
{
 if (RAExecAppWindow) {
  RemoveAppWindow(RAExecAppWindow);
  RAExecAppWindow=NULL;
 }
 HandleAppMsg=HandleMainWindowAppMsg;
 if (RAExecWindowObj) {
  DisposeObject(RAExecWindowObj);
  RAExecWindowObj=NULL;
 }
 ClearExecObjects();
 ReqOpen=FALSE;
}

/* OK gadget function. Empty fields are stored as NULL like the original. */
static void *OKGadgetFunc(void)
{
 char *s;
 ULONG v;

 /* Free old strings */
 if (s=CurrentNode->en_Node.ln_Name) free(s);
 CurrentNode->en_Node.ln_Name=NULL;
 if (s=CurrentNode->en_Command) free(s);
 CurrentNode->en_Command=NULL;
 if (s=CurrentNode->en_CurrentDir) free(s);
 CurrentNode->en_CurrentDir=NULL;
 if (s=CurrentNode->en_Output) free(s);
 CurrentNode->en_Output=NULL;
 if (s=CurrentNode->en_Path) free(s);
 CurrentNode->en_Path=NULL;
 if (s=CurrentNode->en_HotKey) free(s);
 CurrentNode->en_HotKey=NULL;
 if (s=CurrentNode->en_PubScreen) free(s);
 CurrentNode->en_PubScreen=NULL;

 /* Duplicate new strings */
 if (((CurrentNode->en_Node.ln_Name=DuplicateRAString(RAExecNameStrObj))
       != (char *) -1) &&
     ((CurrentNode->en_Command=DuplicateRAString(RAExecCmdStrObj))
       != (char *) -1) &&
     ((CurrentNode->en_CurrentDir=DuplicateRAString(RAExecCurdirStrObj))
       != (char *) -1) &&
     ((CurrentNode->en_Output=DuplicateRAString(RAExecOutputStrObj))
       != (char *) -1) &&
     ((CurrentNode->en_Path=DuplicateRAString(RAExecPathStrObj))
       != (char *) -1) &&
     ((CurrentNode->en_HotKey=DuplicateRAString(RAExecHotkeyStrObj))
       != (char *) -1) &&
     ((CurrentNode->en_PubScreen=DuplicateRAString(RAExecPscreenStrObj))
       != (char *) -1)) {
  /* Copy integer gadget values */
  v=0;
  GetAttr(INTEGER_Number,RAExecStackObj,&v);
  CurrentNode->en_Stack=v;
  v=0;
  GetAttr(INTEGER_Number,RAExecPrioObj,&v);
  CurrentNode->en_Priority=(WORD)(LONG)v;
  v=0;
  GetAttr(INTEGER_Number,RAExecDelayObj,&v);
  CurrentNode->en_Delay=(LONG)v;

  /* Exec type and flags are tracked in CurrentNode by the handler */
  return((void *)CurrentNode);
 }

 /* Couldn't copy strings: -1 must not reach FreeExecNode() */
 if (CurrentNode->en_Node.ln_Name==(char *)-1) CurrentNode->en_Node.ln_Name=NULL;
 if (CurrentNode->en_Command==(char *)-1) CurrentNode->en_Command=NULL;
 if (CurrentNode->en_CurrentDir==(char *)-1) CurrentNode->en_CurrentDir=NULL;
 if (CurrentNode->en_Output==(char *)-1) CurrentNode->en_Output=NULL;
 if (CurrentNode->en_Path==(char *)-1) CurrentNode->en_Path=NULL;
 if (CurrentNode->en_HotKey==(char *)-1) CurrentNode->en_HotKey=NULL;
 if (CurrentNode->en_PubScreen==(char *)-1) CurrentNode->en_PubScreen=NULL;
 FreeExecNode((struct Node *)CurrentNode);
 CurrentNode=NULL;
 return((void *)-1);
}

/* Cancel/close: discard the copied node */
static void *CancelFunc(void)
{
 if (CurrentNode) {
  FreeExecNode((struct Node *)CurrentNode);
  CurrentNode=NULL;
 }
 return((void *)-1);
}

/* Toggle a flag and its check box */
static void ToggleFlag(ULONG flag, Object *cb)
{
 CurrentNode->en_Flags^=flag;
 SetRAGadgetAttr(RAExecWindowObj,cb,GA_Selected,
                 (CurrentNode->en_Flags & flag) ? TRUE : FALSE);
}

static BOOL HandleRAExecWindowEvent(Object *windowObj, ULONG result, UWORD code)
{
 ULONG v;
 UBYTE key;

 (void)windowObj;

 switch (result & WMHI_CLASSMASK) {
  case WMHI_CLOSEWINDOW:
   SubWindowRAReturnData=CancelFunc();
   return(TRUE);

  case WMHI_GADGETUP:
   switch (result & WMHI_GADGETMASK) {
    case G_EXEC_TYPE:        /* Save type */
                             v=code;
                             GetAttr(CHOOSER_Selected,RAExecTypeChooserObj,&v);
                             CurrentNode->en_ExecType=(UWORD)v;
                             break;
    case G_EXEC_CMD_BUT:     CommandGadgetFunc();
                             break;
    case G_EXEC_CURDIR_BUT:  CurDirGadgetFunc();
                             break;
    case G_EXEC_PATH_BUT:    PathGadgetFunc();
                             break;
    case G_EXEC_OUTPUT_BUT:  OutputGadgetFunc();
                             break;
    case G_EXEC_PSCREEN_BUT: OpenExecListRequester(LISTREQ_PUBSC,
                                                   G_EXEC_PSCREEN_STR);
                             break;
    case G_EXEC_ARGS:        v=0;
                             GetAttr(GA_Selected,RAExecArgsObj,&v);
                             if (v) CurrentNode->en_Flags|=EXPOF_ARGS;
                             else   CurrentNode->en_Flags&=~EXPOF_ARGS;
                             break;
    case G_EXEC_TOFRONT:     v=0;
                             GetAttr(GA_Selected,RAExecToFrontObj,&v);
                             if (v) CurrentNode->en_Flags|=EXPOF_TOFRONT;
                             else   CurrentNode->en_Flags&=~EXPOF_TOFRONT;
                             break;
    case G_EXEC_OK:          SubWindowRAReturnData=OKGadgetFunc();
                             return(TRUE);
    case G_EXEC_CANCEL:      SubWindowRAReturnData=CancelFunc();
                             return(TRUE);
   }
   break;

  case WMHI_VANILLAKEY:
   key=(UBYTE)(result & WMHI_KEYMASK);
   switch (MatchVanillaKey(key,KeyArray)) {
    case KEY_NAME:    MyActivateGadget(RAExecNameStrObj);
                      break;
    case KEY_TYPE:    {
                       ULONG oldtype=CurrentNode->en_ExecType;
                       ULONG newtype;

                       /* Forward or backward cycle */
                       if (islower(key))
                        newtype=(oldtype+1) % (TMET_Network+1);
                       else
                        newtype=(oldtype>0) ? oldtype-1 : TMET_Network;

                       SetRAGadgetAttr(RAExecWindowObj,RAExecTypeChooserObj,
                                       CHOOSER_Selected,newtype);
                       CurrentNode->en_ExecType=(UWORD)newtype;
                      }
                      break;
    case KEY_COMMAND: CommandGadgetFunc();
                      break;
    case KEY_HOTKEY:  MyActivateGadget(RAExecHotkeyStrObj);
                      break;
    case KEY_STACK:   MyActivateGadget(RAExecStackObj);
                      break;
    case KEY_PRIO:    MyActivateGadget(RAExecPrioObj);
                      break;
    case KEY_DELAY:   MyActivateGadget(RAExecDelayObj);
                      break;
    case KEY_CURDIR:  CurDirGadgetFunc();
                      break;
    case KEY_PATH:    PathGadgetFunc();
                      break;
    case KEY_OUTPUT:  OutputGadgetFunc();
                      break;
    case KEY_PSCREEN: OpenExecListRequester(LISTREQ_PUBSC,G_EXEC_PSCREEN_STR);
                      break;
    case KEY_ARGS:    ToggleFlag(EXPOF_ARGS,RAExecArgsObj);
                      break;
    case KEY_FRONT:   ToggleFlag(EXPOF_TOFRONT,RAExecToFrontObj);
                      break;
    case KEY_OK:      SubWindowRAReturnData=OKGadgetFunc();
                      return(TRUE);
    case KEY_CANCEL:  SubWindowRAReturnData=CancelFunc();
                      return(TRUE);
   }
   break;
 }
 return(FALSE);
}

BOOL OpenExecEditWindow(struct Node *node, struct Window *parent)
{
 Object *layout;
 struct Window *w;
 char *cmd;
 char *curdir;
 char *path;
 char *output;
 char *hotkey;
 char *pscreen;
 char *name;

 if (RAExecWindowObj || !ExecTypeChooserLabels) return(FALSE);
 if (!(CurrentNode=(struct ExecNode *)CopyExecNode(node)))
  return(FALSE);
 name=CurrentNode->en_Node.ln_Name ? CurrentNode->en_Node.ln_Name : "";
 cmd=CurrentNode->en_Command ? CurrentNode->en_Command : "";
 curdir=CurrentNode->en_CurrentDir ? CurrentNode->en_CurrentDir : "";
 path=CurrentNode->en_Path ? CurrentNode->en_Path : "";
 output=CurrentNode->en_Output ? CurrentNode->en_Output : "";
 hotkey=CurrentNode->en_HotKey ? CurrentNode->en_HotKey : "";
 pscreen=CurrentNode->en_PubScreen ? CurrentNode->en_PubScreen : "";

 RAExecLayout=layout=VGroupObject,
  LAYOUT_SpaceOuter,TRUE,LAYOUT_SpaceInner,TRUE,LAYOUT_BevelStyle,BVS_THIN,
  StartMember,RAExecNameStrObj=StringObject,GA_ID,G_EXEC_NAME,GA_RelVerify,TRUE,GA_TabCycle,TRUE,STRINGA_TextVal,name,STRINGA_MaxChars,SGBUFLEN,EndMember,MemberLabel((ULONG)AppStrings[MSG_WINDOW_NAME_GAD]),
  StartMember,RAExecTypeChooserObj=ChooserObject,GA_ID,G_EXEC_TYPE,GA_RelVerify,TRUE,CHOOSER_PopUp,TRUE,CHOOSER_Labels,ExecTypeChooserLabels,CHOOSER_Selected,CurrentNode->en_ExecType,EndMember,MemberLabel((ULONG)AppStrings[MSG_EXECWIN_EXECTYPE_GAD]),
  StartMember,HGroupObject,ButtonObject,GA_ID,G_EXEC_CMD_BUT,GA_RelVerify,TRUE,GA_Text,(ULONG)AppStrings[MSG_WINDOW_COMMAND_GAD],ButtonEnd,RAExecCmdStrObj=StringObject,GA_ID,G_EXEC_CMD_STR,GA_RelVerify,TRUE,GA_TabCycle,TRUE,STRINGA_TextVal,cmd,STRINGA_MaxChars,SGBUFLEN,EndGroup,EndMember,MemberLabel((ULONG)AppStrings[MSG_WINDOW_COMMAND_GAD]),
  StartMember,RAExecHotkeyStrObj=StringObject,GA_ID,G_EXEC_HOTKEY,GA_RelVerify,TRUE,GA_TabCycle,TRUE,STRINGA_TextVal,hotkey,STRINGA_MaxChars,SGBUFLEN,EndMember,MemberLabel((ULONG)AppStrings[MSG_WINDOW_HOTKEY_GAD]),
  StartMember,RAExecStackObj=IntegerObject,GA_ID,G_EXEC_STACK,GA_RelVerify,TRUE,GA_TabCycle,TRUE,INTEGER_Minimum,0,INTEGER_Maximum,0x7fffffffL,INTEGER_Number,CurrentNode->en_Stack,INTEGER_MaxChars,10,EndMember,MemberLabel((ULONG)AppStrings[MSG_EXECWIN_STACK_GAD]),
  StartMember,RAExecPrioObj=IntegerObject,GA_ID,G_EXEC_PRIO,GA_RelVerify,TRUE,GA_TabCycle,TRUE,INTEGER_Minimum,-128,INTEGER_Maximum,127,INTEGER_Number,(LONG)CurrentNode->en_Priority,INTEGER_MaxChars,4,EndMember,MemberLabel((ULONG)AppStrings[MSG_EXECWIN_PRIORITY_GAD]),
  StartMember,RAExecDelayObj=IntegerObject,GA_ID,G_EXEC_DELAY,GA_RelVerify,TRUE,GA_TabCycle,TRUE,INTEGER_Minimum,-0x7fffffffL,INTEGER_Maximum,0x7fffffffL,INTEGER_Number,CurrentNode->en_Delay,INTEGER_MaxChars,10,EndMember,MemberLabel((ULONG)AppStrings[MSG_EXECWIN_DELAY_GAD]),
  StartMember,HGroupObject,ButtonObject,GA_ID,G_EXEC_CURDIR_BUT,GA_RelVerify,TRUE,GA_Text,(ULONG)AppStrings[MSG_EXECWIN_CURRENTDIR_GAD],ButtonEnd,RAExecCurdirStrObj=StringObject,GA_ID,G_EXEC_CURDIR_STR,GA_RelVerify,TRUE,GA_TabCycle,TRUE,STRINGA_TextVal,curdir,STRINGA_MaxChars,SGBUFLEN,EndGroup,EndMember,MemberLabel((ULONG)AppStrings[MSG_EXECWIN_CURRENTDIR_GAD]),
  StartMember,HGroupObject,ButtonObject,GA_ID,G_EXEC_PATH_BUT,GA_RelVerify,TRUE,GA_Text,(ULONG)AppStrings[MSG_EXECWIN_PATH_GAD],ButtonEnd,RAExecPathStrObj=StringObject,GA_ID,G_EXEC_PATH_STR,GA_RelVerify,TRUE,GA_TabCycle,TRUE,STRINGA_TextVal,path,STRINGA_MaxChars,SGBUFLEN,EndGroup,EndMember,MemberLabel((ULONG)AppStrings[MSG_EXECWIN_PATH_GAD]),
  StartMember,HGroupObject,ButtonObject,GA_ID,G_EXEC_OUTPUT_BUT,GA_RelVerify,TRUE,GA_Text,(ULONG)AppStrings[MSG_EXECWIN_OUTPUT_GAD],ButtonEnd,RAExecOutputStrObj=StringObject,GA_ID,G_EXEC_OUTPUT_STR,GA_RelVerify,TRUE,GA_TabCycle,TRUE,STRINGA_TextVal,output,STRINGA_MaxChars,SGBUFLEN,EndGroup,EndMember,MemberLabel((ULONG)AppStrings[MSG_EXECWIN_OUTPUT_GAD]),
  StartMember,HGroupObject,ButtonObject,GA_ID,G_EXEC_PSCREEN_BUT,GA_RelVerify,TRUE,GA_Text,(ULONG)AppStrings[MSG_WINDOW_PUBSCREEN_GAD],ButtonEnd,RAExecPscreenStrObj=StringObject,GA_ID,G_EXEC_PSCREEN_STR,GA_RelVerify,TRUE,GA_TabCycle,TRUE,STRINGA_TextVal,pscreen,STRINGA_MaxChars,SGBUFLEN,EndGroup,EndMember,MemberLabel((ULONG)AppStrings[MSG_WINDOW_PUBSCREEN_GAD]),
  StartMember,RAExecArgsObj=CheckBoxObject,GA_ID,G_EXEC_ARGS,GA_RelVerify,TRUE,GA_Selected,(CurrentNode->en_Flags&EXPOF_ARGS)?TRUE:FALSE,GA_Text,(ULONG)AppStrings[MSG_EXECWIN_ARGUMENTS_GAD],EndMember,
  StartMember,RAExecToFrontObj=CheckBoxObject,GA_ID,G_EXEC_TOFRONT,GA_RelVerify,TRUE,GA_Selected,(CurrentNode->en_Flags&EXPOF_TOFRONT)?TRUE:FALSE,GA_Text,(ULONG)AppStrings[MSG_EXECWIN_TOFRONT_GAD],EndMember,
  StartHGroup,EvenSized,StartMember,ButtonObject,GA_ID,G_EXEC_OK,GA_RelVerify,TRUE,GA_Text,(ULONG)AppStrings[MSG_WINDOW_OK_GAD],ButtonEnd,StartMember,ButtonObject,GA_ID,G_EXEC_CANCEL,GA_RelVerify,TRUE,GA_Text,(ULONG)AppStrings[MSG_WINDOW_CANCEL_GAD],ButtonEnd,EndGroup,
 EndGroup;

 if (!layout) {
  ClearExecObjects();
  CancelFunc();
  return(FALSE);
 }

 RAExecWindowObj=WindowObject,
  WA_PubScreen,PublicScreen,
  WA_Flags,WFLG_CLOSEGADGET|WFLG_DRAGBAR|WFLG_DEPTHGADGET|WFLG_RMBTRAP|WFLG_ACTIVATE,
  WA_IDCMP,EXEC_IDCMP,
  WA_Title,AppStrings[MSG_EXECWIN_TITLE],
  WINDOW_RefWindow,parent,
  WINDOW_Position,WPOS_CENTERWINDOW,
  WINDOW_ParentGroup,layout,
 EndWindow;

 if (!RAExecWindowObj) {
  DisposeObject(layout);
  ClearExecObjects();
  CancelFunc();
  return(FALSE);
 }

 if (!(w=(struct Window *)RA_OpenWindow(RAExecWindowObj))) {
  DisposeObject(RAExecWindowObj);
  RAExecWindowObj=NULL;
  ClearExecObjects();
  CancelFunc();
  return(FALSE);
 }

 CurrentWindow=w;
 SubWindowPort=w->UserPort;
 SubWindowHandler=NULL;
 SubWindowRAObject=RAExecWindowObj;
 SubWindowRAHandler=HandleRAExecWindowEvent;
 SubWindowRACloseFunc=CloseRAExecWindow;
 ReqOpen=FALSE;

 /* Set up file requester parameters */
 FileReqParms.frp_Window=w;
 FileReqParms.frp_OKText=AppStrings[MSG_FILEREQ_OK_GAD];
 FileReqParms.frp_Flags1=FRF_DOPATTERNS;

 /* Add as AppWindow (fails if the Workbench is NOT running) */
 RAExecAppWindow=NULL;
 if (WorkbenchBase && WBScreen)
  RAExecAppWindow=AddAppWindowA(0,0,w,AppMsgPort,NULL);
 if (RAExecAppWindow)
  HandleAppMsg=HandleExecEditWindowAppMsg;

 /* Activate first gadget */
 MyActivateGadget(RAExecNameStrObj);

 return(TRUE);
}

/* Handle application messages: tool/project icon dropped on the window */
void HandleExecEditWindowAppMsg(struct AppMessage *msg)
{
 struct WBArg *wa;

 DEBUG_PRINTF("AppMsg 0x%08lx\n",msg);

 if (!RAExecWindowObj || !CurrentNode) return;

 /* Get first argument */
 if (wa=msg->am_ArgList) {
  BPTR olddir;
  struct DiskObject *dobj;

  /* Go to new current dir */
  olddir=CurrentDir(wa->wa_Lock);

  /* Get icon */
  if (dobj=GetDiskObjectNew(wa->wa_Name)) {
   char *command=NULL;

   /* Get program name */
   switch (dobj->do_Type) {
    case WBTOOL:
    case WBPROJECT: command=(char *) wa->wa_Name;
                    break;
    default:        DisplayBeep(NULL);
                    break;
   }

   /* Command string valid? */
   if (command) {
    char *dirbuf;

    if (dirbuf=malloc(4096)) {
     /* Get current dir name */
     if (NameFromLock(wa->wa_Lock,dirbuf,4096)) {
      /* Set new gadget values */
      CurrentNode->en_ExecType=TMET_WB;
      SetRAGadgetAttr(RAExecWindowObj,RAExecTypeChooserObj,
                      CHOOSER_Selected,TMET_WB);
      SetRAGadgetAttr(RAExecWindowObj,RAExecNameStrObj,STRINGA_TextVal,
                      (ULONG)wa->wa_Name);
      SetRAGadgetAttr(RAExecWindowObj,RAExecCmdStrObj,STRINGA_TextVal,
                      (ULONG)command);
      SetRAGadgetAttr(RAExecWindowObj,RAExecCurdirStrObj,STRINGA_TextVal,
                      (ULONG)dirbuf);

      /* Tool? Yes, set stack */
      if (dobj->do_Type==WBTOOL)
       SetRAGadgetAttr(RAExecWindowObj,RAExecStackObj,INTEGER_Number,
                       (ULONG)dobj->do_StackSize);
     }
     free(dirbuf);
    }
   }

   FreeDiskObject(dobj);
  } else
   DisplayBeep(NULL);
  CurrentDir(olddir);
 }
}

/* List requester finished: set string, re-enable window, restore state */
void UpdateExecEditWindow(void *data)
{
 struct Window *w;
 Object *gad;
 char *new;

 gad=(CurrentGadgetNum==G_EXEC_CMD_STR) ? RAExecCmdStrObj : RAExecPscreenStrObj;

 /* Got data? */
 if (data != LREQRET_CANCEL) {
  /* Selected something? */
  new=(data == LREQRET_NOSELECT) ? NULL : ((struct Node *) data)->ln_Name;
  if (!new) new="";

  SetRAGadgetAttr(RAExecWindowObj,gad,STRINGA_TextVal,(ULONG)new);
 }

 if (w=GetRAWindow(RAExecWindowObj)) {
  /* Enable window */
  EnableWindow(w,&DummyReq,EXEC_IDCMP);

  SubWindowPort=w->UserPort;
  SubWindowHandler=NULL;
  SubWindowRAObject=RAExecWindowObj;
  SubWindowRAHandler=HandleRAExecWindowEvent;
  SubWindowRACloseFunc=CloseRAExecWindow;
  CurrentWindow=w;
  FileReqParms.frp_Window=w;

  /* Activate string gadget */
  if (data != LREQRET_CANCEL) MyActivateGadget(gad);
 }

 /* Restore update function pointer */
 UpdateWindow=UpdateMainWindow;
 ReqOpen=FALSE;
}

/* The ReAction exec window is driven by HandleRAExecWindowEvent() */
void *HandleExecEditWindowIDCMP(struct IntuiMessage *msg)
{
 (void)msg;
 return(NULL);
}

struct Node *ReadExecNode(UBYTE *buf, ULONG size)
{
 struct ExecNode *en;
 struct ExecPrefsObject *epo;
 ULONG sbits;
 UBYTE *ptr;

 (void)size;
 epo=(struct ExecPrefsObject *)buf;
 sbits=epo->epo_StringBits;
 ptr=(UBYTE *)&epo[1];

 if (en=AllocMem(sizeof(struct ExecNode),MEMF_PUBLIC|MEMF_CLEAR)) {

  if ((!(sbits & EXPO_NAME) || (en->en_Node.ln_Name=GetConfigStr(&ptr))) &&
      (!(sbits & EXPO_COMMAND) || (en->en_Command=GetConfigStr(&ptr))) &&
      (!(sbits & EXPO_CURDIR) || (en->en_CurrentDir=GetConfigStr(&ptr))) &&
      (!(sbits & EXPO_HOTKEY) || (en->en_HotKey=GetConfigStr(&ptr))) &&
      (!(sbits & EXPO_OUTPUT) || (en->en_Output=GetConfigStr(&ptr))) &&
      (!(sbits & EXPO_PATH) || (en->en_Path=GetConfigStr(&ptr))) &&
      (!(sbits & EXPO_PSCREEN) || (en->en_PubScreen=GetConfigStr(&ptr)))) {
   en->en_Flags=epo->epo_Flags;
   en->en_ExecType=epo->epo_ExecType;
   en->en_Priority=epo->epo_Priority;
   en->en_Delay=epo->epo_Delay;
   en->en_Stack=epo->epo_Stack;
   return((struct Node *)en);
  }
  FreeExecNode((struct Node *)en);
 }
 return(NULL);
}

BOOL WriteExecNode(struct IFFHandle *iff, UBYTE *buf, struct Node *node)
{
 struct ExecNode *en=(struct ExecNode *) node;
 struct ExecPrefsObject *epo=(struct ExecPrefsObject *) buf;
 ULONG sbits=0;
 UBYTE *ptr=(UBYTE *) &epo[1];

 if (PutConfigStr(en->en_Node.ln_Name,&ptr)) sbits|=EXPO_NAME;
 if (PutConfigStr(en->en_Command,&ptr)) sbits|=EXPO_COMMAND;
 if (PutConfigStr(en->en_CurrentDir,&ptr)) sbits|=EXPO_CURDIR;
 if (PutConfigStr(en->en_HotKey,&ptr)) sbits|=EXPO_HOTKEY;
 if (PutConfigStr(en->en_Output,&ptr)) sbits|=EXPO_OUTPUT;
 if (PutConfigStr(en->en_Path,&ptr)) sbits|=EXPO_PATH;
 if (PutConfigStr(en->en_PubScreen,&ptr)) sbits|=EXPO_PSCREEN;
 epo->epo_StringBits=sbits;
 epo->epo_Flags=en->en_Flags;
 epo->epo_ExecType=en->en_ExecType;
 epo->epo_Priority=en->en_Priority;
 epo->epo_Delay=en->en_Delay;
 epo->epo_Stack=en->en_Stack;
 sbits=ptr-buf;

 if (PushChunk(iff,0,ID_TMEX,sbits)) return(FALSE);
 if (WriteChunkBytes(iff,buf,sbits)!=sbits) return(FALSE);
 if (PopChunk(iff)) return(FALSE);
 return(TRUE);
}
