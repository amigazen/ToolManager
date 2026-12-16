/*
 * ToolManager.c  V2.1
 *
 * Start & quit ToolManager
 *
 * (c) 1990-1993 Stefan Becker
 */

#ifndef __COMMODORE_DATE__
#define __COMMODORE_DATE__ __DATE__
#endif

#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/locale.h>
#include <proto/alib.h>
#include <classes/requester.h>
#include <proto/requester.h>
#include "proto/toolmanager.h"

#include <stdlib.h>
#define CATCOMP_NUMBERS
#define CATCOMP_STRINGS
#include "/locale/toolmanager.h"

extern struct ExecBase *SysBase;
extern struct IntuitionBase *IntuitionBase;
struct Library *ToolManagerBase; /* Supress DICE auto-open */
extern struct LocaleBase *LocaleBase;
struct EasyStruct es={sizeof(struct EasyStruct),0,"ToolManager",
                      MSG_UTILITIES_QUITREQ_TEXT_STR,
                      MSG_UTILITIES_QUITREQ_GAD_STR};
struct Library *RequesterBase=NULL; /* requester.class, optional */
const char VersionString[]="\0$VER: ToolManager_Starter 2.1 ("
                           __COMMODORE_DATE__ ")";

/* Ask the user to confirm quitting. Uses requester.class (V47+) when it is
   installed, otherwise EasyRequestArgs(). Returns TRUE if the first gadget
   ("Ok") was selected; both requesters number the gadgets 1,2,...,0. */
static BOOL ConfirmQuit(void)
{
 BOOL rc=FALSE;
 Object *reqobj;

 /* Try to open requester.class (optional, V47+) */
 RequesterBase=OpenLibrary("requester.class",47);

 if (RequesterBase &&
     (reqobj=NewObject(REQUESTER_GetClass(),NULL,TAG_DONE))) {
  struct orRequest reqmsg;
  struct TagItem tags[5];
  struct Screen *screen;

  /* No window to attach to: the requester opens on the default public
     screen, which has to be locked while it is open */
  if (screen=LockPubScreen(NULL)) {
   tags[0].ti_Tag=REQ_Type;       tags[0].ti_Data=REQTYPE_INFO;
   tags[1].ti_Tag=REQ_TitleText;  tags[1].ti_Data=(ULONG)es.es_Title;
   tags[2].ti_Tag=REQ_BodyText;   tags[2].ti_Data=(ULONG)es.es_TextFormat;
   tags[3].ti_Tag=REQ_GadgetText; tags[3].ti_Data=(ULONG)es.es_GadgetFormat;
   tags[4].ti_Tag=TAG_DONE;       tags[4].ti_Data=0;

   reqmsg.MethodID=RM_OPENREQ;
   reqmsg.or_Attrs=tags;
   reqmsg.or_Window=NULL;
   reqmsg.or_Screen=screen;
   rc=(DoMethodA(reqobj,(Msg)&reqmsg)==1);
   UnlockPubScreen(NULL,screen);
  }
  DisposeObject(reqobj);
 } else
  /* No requester.class: classic EasyRequest */
  rc=(EasyRequestArgs(NULL,&es,NULL,NULL)==1);

 if (RequesterBase) {
  CloseLibrary(RequesterBase);
  RequesterBase=NULL;
 }
 return(rc);
}

/* CLI entry point */
int main(int argc, char *argv[])
{
 struct Task *t;

 /* Find handler task */
 t=FindTask("ToolManager Handler");

 /* Now open library */
 if (ToolManagerBase=OpenLibrary(TMLIBNAME,0)) {
  /* Handler active? Yes, call quit function */
  if (t) {
   struct Catalog *Catalog=NULL;

   /* Try to open locale.library */
   if (LocaleBase=OpenLibrary("locale.library",38)) {

    /* Try to get catalog for current language */
    if (Catalog=OpenCatalog(NULL,"toolmanager.catalog",
                            OC_BuiltInLanguage, "english",
                            OC_Version,         3,
                            TAG_DONE)) {
     /* Get translation strings */
     es.es_TextFormat=GetCatalogStr(Catalog,MSG_UTILITIES_QUITREQ_TEXT,
                                    es.es_TextFormat);
     es.es_GadgetFormat=GetCatalogStr(Catalog,MSG_UTILITIES_QUITREQ_GAD,
                                      es.es_GadgetFormat);
    }
   }

   /* Show requester */
   if (ConfirmQuit()) (void)QuitToolManager();

   /* Free locale stuff */
   if (LocaleBase) {
    if (Catalog) CloseCatalog(Catalog);
    CloseLibrary(LocaleBase);
   }
  }
  CloseLibrary(ToolManagerBase);
 }
 exit(0);
}

/* WB entry point */
int wbmain(struct WBStartup *wbs)
{
 return(main(0,0));
}
