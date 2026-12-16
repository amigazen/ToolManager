/*
 * listreq.c  V2.2 / RAprefs
 *
 * List requester: ReAction GUI (WindowObject + ListBrowserObject + Ok/Cancel).
 * Integrates via SubWindowRAObject and the main loop RA_HandleInput path.
 * The caller disables its own window and sets UpdateWindow; on close the
 * main loop calls UpdateWindow with the selected node, LREQRET_NOSELECT or
 * LREQRET_CANCEL (same protocol as the GadTools list requester).
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "RAprefsConf.h"

#ifndef LBRE_DOUBLECLICK
#define LBRE_DOUBLECLICK 16
#endif

#define GAD_LIST   1
#define GAD_OK     2
#define GAD_CANCEL 3

/* Gadget vanilla key data */
#define KEY_OK     0
#define KEY_CANCEL 1
static char KeyArray[KEY_CANCEL+2];

static struct List *CurrentList;
static struct List listReqBrowserList;
static Object *RAListReqWindowObj;
static Object *RAListReqBrowserObj;
static char *ListReqTitle;

/* Free list browser nodes built from CurrentList */
static void FreeListReqBrowserList(void)
{
 struct Node *n;

 while (n=RemHead(&listReqBrowserList))
  FreeListBrowserNode((struct ListBrowserNode *)n);
}

/* Build ListBrowser node list from CurrentList (same pattern as main window) */
static void BuildListReqBrowserList(void)
{
 struct Node *node;

 FreeListReqBrowserList();
 node=GetHead(CurrentList);
 while (node) {
  struct ListBrowserNode *lbnode;

  lbnode=AllocListBrowserNode(1,LBNCA_CopyText,TRUE,LBNCA_Text,
    node->ln_Name ? node->ln_Name : "",TAG_END);
  if (lbnode)
   AddTail(&listReqBrowserList,(struct Node *)lbnode);
  node=GetSucc(node);
 }
}

/* Called from main loop when ReAction list requester is closed */
static void CloseRAListRequester(void)
{
 if (RAListReqWindowObj) {
  DisposeObject(RAListReqWindowObj);
  RAListReqWindowObj=NULL;
 }
 RAListReqBrowserObj=NULL;
 FreeListReqBrowserList();
}

/* Return the struct Node* at index in CurrentList, or NULL */
static struct Node *GetNodeAtIndex(LONG index)
{
 struct Node *node;

 if (index<0) return(NULL);
 node=GetHead(CurrentList);
 while (index>0 && node) {
  node=GetSucc(node);
  index--;
 }
 return(node);
}

/* Currently selected node or LREQRET_NOSELECT (Ok gadget / key / dblclick) */
static void *SelectedResult(void)
{
 LONG sel;
 struct Node *node;

 sel=-1;
 if (RAListReqBrowserObj)
  GetAttr(LISTBROWSER_Selected,RAListReqBrowserObj,(ULONG *)&sel);
 node=GetNodeAtIndex(sel);
 return(node ? (void *)node : LREQRET_NOSELECT);
}

/* ReAction list requester event handler; returns TRUE when requester should close */
static BOOL HandleRAListReqEvent(Object *windowObj, ULONG result, UWORD code)
{
 (void)windowObj;
 (void)code;

 switch (result & WMHI_CLASSMASK) {
  case WMHI_CLOSEWINDOW:
   SubWindowRAReturnData=LREQRET_CANCEL;
   return(TRUE);

  case WMHI_GADGETUP:
   switch (result & WMHI_GADGETMASK) {
    case GAD_OK:
     SubWindowRAReturnData=SelectedResult();
     return(TRUE);

    case GAD_CANCEL:
     SubWindowRAReturnData=LREQRET_CANCEL;
     return(TRUE);

    case GAD_LIST: {
     ULONG relEvent;

     /* Double-click on list item: close with selection (match original prefs) */
     relEvent=0;
     if (RAListReqBrowserObj)
      GetAttr(LISTBROWSER_RelEvent,RAListReqBrowserObj,&relEvent);
     if (relEvent==LBRE_DOUBLECLICK) {
      SubWindowRAReturnData=SelectedResult();
      return(TRUE);
     }
     break;
    }
   }
   break;

  case WMHI_VANILLAKEY:
   switch (MatchVanillaKey((UBYTE)(result & WMHI_KEYMASK),KeyArray)) {
    case KEY_OK:
     SubWindowRAReturnData=SelectedResult();
     return(TRUE);
    case KEY_CANCEL:
     SubWindowRAReturnData=LREQRET_CANCEL;
     return(TRUE);
   }
   break;
 }

 return(FALSE);
}

/* Init list requester (no layout calc needed for ReAction) */
void InitListRequester(UWORD left, UWORD fheight)
{
 (void)left;
 (void)fheight;
 NewList(&listReqBrowserList);

 KeyArray[KEY_OK]      =FindVanillaKey(AppStrings[MSG_WINDOW_OK_GAD]);
 KeyArray[KEY_CANCEL]  =FindVanillaKey(AppStrings[MSG_WINDOW_CANCEL_GAD]);
 KeyArray[KEY_CANCEL+1]='\0';
}

/* Open list requester (ReAction) */
BOOL OpenListRequester(ULONG type, struct Window *oldwindow)
{
 Object *layout;
 struct Window *w;

 if (RAListReqWindowObj) return(FALSE);

 switch (type) {
  case LISTREQ_EXEC:  CurrentList=&ObjectLists[TMOBJTYPE_EXEC];
                      ListReqTitle=AppStrings[MSG_LISTREQ_TITLE_EXEC];
                      break;
  case LISTREQ_IMAGE: CurrentList=&ObjectLists[TMOBJTYPE_IMAGE];
                      ListReqTitle=AppStrings[MSG_LISTREQ_TITLE_IMAGE];
                      break;
  case LISTREQ_SOUND: CurrentList=&ObjectLists[TMOBJTYPE_SOUND];
                      ListReqTitle=AppStrings[MSG_LISTREQ_TITLE_SOUND];
                      break;
  case LISTREQ_DOCK:  CurrentList=&ObjectLists[TMOBJTYPE_DOCK];
                      ListReqTitle=AppStrings[MSG_LISTREQ_TITLE_DOCK];
                      break;
  case LISTREQ_PUBSC: CurrentList=&PubScreenList;
                      ListReqTitle=AppStrings[MSG_LISTREQ_TITLE_PUBSCREEN];
                      break;
  default:
   return(FALSE);
 }

 BuildListReqBrowserList();

 layout=VGroupObject,
  LAYOUT_SpaceOuter,TRUE,
  LAYOUT_SpaceInner,TRUE,
  LAYOUT_BevelStyle,BVS_THIN,
  StartMember,
   RAListReqBrowserObj=ListBrowserObject,
    GA_ID,GAD_LIST,
    GA_RelVerify,TRUE,
    LISTBROWSER_Labels,&listReqBrowserList,
    LISTBROWSER_ShowSelected,TRUE,
   EndMember,
  StartHGroup,EvenSized,
   StartMember,ButtonObject,GA_ID,GAD_OK,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_OK_GAD],ButtonEnd,
   StartMember,ButtonObject,GA_ID,GAD_CANCEL,GA_RelVerify,TRUE,GA_Text,AppStrings[MSG_WINDOW_CANCEL_GAD],ButtonEnd,
  EndGroup,
  CHILD_WeightedHeight,0,
 EndGroup;

 if (!layout) {
  RAListReqBrowserObj=NULL;
  FreeListReqBrowserList();
  return(FALSE);
 }

 RAListReqWindowObj=WindowObject,
  WA_PubScreen,PublicScreen,
  WA_Flags,WFLG_CLOSEGADGET|WFLG_DRAGBAR|WFLG_DEPTHGADGET|WFLG_RMBTRAP|WFLG_ACTIVATE,
  WA_IDCMP,IDCMP_CLOSEWINDOW|IDCMP_GADGETUP|IDCMP_VANILLAKEY,
  WA_Title,ListReqTitle,
  WINDOW_RefWindow,oldwindow,
  WINDOW_Position,WPOS_CENTERWINDOW,
  WINDOW_ParentGroup,layout,
 EndWindow;

 if (!RAListReqWindowObj) {
  DisposeObject(layout);
  RAListReqBrowserObj=NULL;
  FreeListReqBrowserList();
  return(FALSE);
 }

 if (!(w=(struct Window *)RA_OpenWindow(RAListReqWindowObj))) {
  DisposeObject(RAListReqWindowObj);
  RAListReqWindowObj=NULL;
  RAListReqBrowserObj=NULL;
  FreeListReqBrowserList();
  return(FALSE);
 }

 CurrentWindow=w;
 SubWindowPort=w->UserPort;
 SubWindowHandler=NULL;
 SubWindowRAObject=RAListReqWindowObj;
 SubWindowRAHandler=HandleRAListReqEvent;
 SubWindowRACloseFunc=CloseRAListRequester;

 return(TRUE);
}

/* Close list requester directly (not via the main loop); clears sub-window state */
void CloseListRequester(void)
{
 if (RAListReqWindowObj) {
  CloseRAListRequester();
  SubWindowRAObject=NULL;
  SubWindowPort=NULL;
  SubWindowRAHandler=NULL;
  SubWindowRACloseFunc=NULL;
 }
}

/* The ReAction list requester is driven by HandleRAListReqEvent() */
void *HandleListRequesterIDCMP(struct IntuiMessage *msg)
{
 (void)msg;
 return(NULL);
}
