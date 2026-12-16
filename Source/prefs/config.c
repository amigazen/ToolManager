/*
 * config.c  V2.1
 *
 * preferences file handling
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "ToolManagerConf.h"

/* misc. data */
#define BUFSIZE 16384
ULONG stopchunks[]={ID_PREF,ID_TMEX,
                    ID_PREF,ID_TMIM,
                    ID_PREF,ID_TMSO,
                    ID_PREF,ID_TMMO,
                    ID_PREF,ID_TMIC,
                    ID_PREF,ID_TMDO,
                    ID_PREF,ID_TMAC};
struct PrefHeader PrefHdrChunk={TMPREFSVERSION,0,0};
UBYTE *ConfigBufferLimit;

/* Function tables */
ReadNodeFuncPtr ReadNodeFunctions[TMOBJTYPES]={
                                               ReadExecNode,
                                               ReadImageNode,
                                               ReadSoundNode,
                                               ReadMenuNode,
                                               ReadIconNode,
                                               ReadDockNode,
                                               ReadAccessNode
                                              };

WriteNodeFuncPtr WriteNodeFunctions[TMOBJTYPES]={
                                                 WriteExecNode,
                                                 WriteImageNode,
                                                 WriteSoundNode,
                                                 WriteMenuNode,
                                                 WriteIconNode,
                                                 WriteDockNode,
                                                 WriteAccessNode
                                                };

/* Names for debug logging in WriteConfigFile */
static const char CfgTypeNames[TMOBJTYPES][7]={
 "EXEC","IMAGE","SOUND","MENU","ICON","DOCK","ACCESS"
};

/* Read config file */
BOOL ReadConfigFile(char *filename)
{
 UBYTE *configbuf;
 BOOL rc=FALSE;

 DEBUG_PRINTF("read config from '%s'\n",filename);

 /* Allocate memory for config buffer */
 if (configbuf=malloc(BUFSIZE)) {
  struct IFFHandle *iff;

  ConfigBufferLimit = configbuf + BUFSIZE;
  DEBUG_PRINTF("config buffer: 0x%08lx\n",configbuf);

  /* Allocate IFF handle */
  if (iff=AllocIFF()) {
   /* Every error will be ignored after this point! */
   rc=TRUE;

   DEBUG_PRINTF("IFF Handle: 0x%08lx\n",iff);

   /* Open IFF File */
   if (iff->iff_Stream=Open(filename,MODE_OLDFILE)) {
    /* Init IFF handle */
    InitIFFasDOS(iff);

    DEBUG_PRINTF("IFF Stream: 0x%08lx\n",iff->iff_Stream);

    /* Open IFF handle */
    if (!OpenIFF(iff,IFFF_READ)) {

     DEBUG_PRINTF("IFF open\n",0);

     /* Start IFF parsing */
     if (!ParseIFF(iff,IFFPARSE_STEP)) {
      struct ContextNode *cn;

      DEBUG_PRINTF("First IFF scan step\n",0);

      /* Check IFF type and set IFF chunk types */
      if ((cn=CurrentChunk(iff)) && (cn->cn_ID==ID_FORM) &&
          (cn->cn_Type==ID_PREF) &&
          !PropChunk(iff,ID_PREF,ID_PRHD) &&
          !StopChunks(iff,(const LONG *)stopchunks,TMOBJTYPES) &&
          !StopOnExit(iff,ID_PREF,ID_FORM) &&
          !ParseIFF(iff,IFFPARSE_SCAN)) {
       /* First stop chunk encountered */
       struct StoredProperty *sp;

       /* Get pointer to PRHD chunk */
       if (sp=FindProp(iff,ID_PREF,ID_PRHD)) {
        struct PrefHeader *ph=(struct PrefHeader *) sp->sp_Data;

        /* Check file version number */
        if (ph->ph_Version==TMPREFSVERSION) {

         /* Parse IFF chunks */
         do {
          /* Get current chunk */
          if (cn=CurrentChunk(iff)) {
           LONG type;

           DEBUG_PRINTF("chunk ID: 0x%08lx",cn->cn_ID);
           DEBUG_PRINTF(" size: 0x%08lx",cn->cn_Size);

           /* Read IFF chunk according to chunk ID */
           switch(cn->cn_ID) {
            case ID_TMEX: type=TMOBJTYPE_EXEC; break;
            case ID_TMIM: type=TMOBJTYPE_IMAGE; break;
            case ID_TMSO: type=TMOBJTYPE_SOUND; break;
            case ID_TMMO: type=TMOBJTYPE_MENU; break;
            case ID_TMIC: type=TMOBJTYPE_ICON; break;
            case ID_TMDO: type=TMOBJTYPE_DOCK; break;
            case ID_TMAC: type=TMOBJTYPE_ACCESS; break;
            default:      type=-1; break;
           }

           DEBUG_PRINTF(" type: %ld\n",type);

           /* valid type? */
           if (type!=-1) {
            ULONG size=cn->cn_Size;

            if (size <= BUFSIZE) {
             /* Read chunk */
             if (ReadChunkBytes(iff,configbuf,size)==size) {
              struct Node *node;

              DEBUG_PRINTF("chunk read\n",0);

              /* Interpret chunk contents */
              if (node=(*ReadNodeFunctions[type])(configbuf,size)) {
               DEBUG_PRINTF("new node: 0x%08lx\n",node);

               /* Make sure ln_Name is valid */
               if (!node->ln_Name) node->ln_Name=strdup("");

               /* Append new node to list */
               AddTail(&ObjectLists[type],node);
              }
             }
            }
           }
          }
         /* Next parse step */
         } while (!ParseIFF(iff,IFFPARSE_SCAN));
        }
       }
      }
     }
     CloseIFF(iff);
    }
    Close(iff->iff_Stream);
   }
   FreeIFF(iff);
  }
  free(configbuf);
 }
 return(rc);
}

/* Write IFF prefs data to an open destination path (may truncate on open) */
static BOOL WriteConfigFileInner(char *filename)
{
 UBYTE *configbuf;
 BOOL rc=FALSE;

 PrefLog("WriteConfig: begin");
 PrefLog(filename ? filename : "(null)");
 DEBUG_PRINTF("Prefs: write config to '%s'\n",filename);

 /* Allocate memory for config buffer */
 if (configbuf=malloc(BUFSIZE)) {
  struct IFFHandle *iff;

  ConfigBufferLimit = configbuf + BUFSIZE;
  PrefLogU("WriteConfig: buffer", (ULONG)configbuf);
  DEBUG_PRINTF("Prefs: config buffer 0x%08lx limit 0x%08lx\n",
               (ULONG)configbuf,(ULONG)ConfigBufferLimit);

  /* Allocate IFF handle */
  if (iff=AllocIFF()) {

   PrefLogU("WriteConfig: AllocIFF", (ULONG)iff);
   DEBUG_PRINTF("Prefs: IFF Handle 0x%08lx\n",(ULONG)iff);

   /* Open IFF File - truncates; notify may fire here for ENV: */
   PrefLog("WriteConfig: Open MODE_NEWFILE");
   if (iff->iff_Stream=Open(filename,MODE_NEWFILE)) {
    /* Init IFF handle */
    InitIFFasDOS(iff);

    PrefLogU("WriteConfig: stream", (ULONG)iff->iff_Stream);
    DEBUG_PRINTF("Prefs: IFF Stream 0x%08lx\n",(ULONG)iff->iff_Stream);

    /* Open IFF handle */
    if (!OpenIFF(iff,IFFF_WRITE)) {

     PrefLog("WriteConfig: OpenIFF WRITE ok");
     DEBUG_PUTSTR("Prefs: IFF write opened\n");

     /* Push FORM IFF chunk */
     if (!PushChunk(iff,ID_PREF,ID_FORM,IFFSIZE_UNKNOWN)) {

      /* Write PRHD IFF chunk */
      if (!PushChunk(iff,0,ID_PRHD,sizeof(struct PrefHeader)) &&
          (WriteChunkBytes(iff,(UBYTE *) &PrefHdrChunk,
                           sizeof(struct PrefHeader))
                            ==sizeof(struct PrefHeader)) &&
          !PopChunk(iff))
       /* Set return code */
       rc=TRUE;

      /* error? */
      if (rc) {
       ULONG i;

       PrefLog("WriteConfig: writing object chunks");
       DEBUG_PUTSTR("Prefs: writing object chunks\n");

       /* No, scan all object lists */
       for (i=0; (i<TMOBJTYPES) && rc; i++) {
        struct Node *node=GetHead(&ObjectLists[i]);
        WriteNodeFuncPtr wnfp=WriteNodeFunctions[i];
        ULONG count=0;

        PrefLog(CfgTypeNames[i]);
        /* Scan list */
        while (node && rc) {
         BOOL wrc;

         PrefLogU("WriteConfig: node", (ULONG)node);
         DEBUG_PRINTF("Prefs: write %s node 0x%08lx '%s'\n",
                      CfgTypeNames[i],(ULONG)node,
                      node->ln_Name ? node->ln_Name : "(null)");
         wrc=(*wnfp)(iff,configbuf,node);
         PrefLogU("WriteConfig: WriteNode rc", (ULONG)wrc);
         DEBUG_PRINTF("Prefs: write %s -> %ld\n",CfgTypeNames[i],
                      (ULONG)wrc);
         if (!wrc) {
          PrefLog("WriteConfig: WriteNode FAIL");
          DEBUG_PUTSTR("Prefs: WriteNode failed\n");
         }
         rc=wrc;
         count++;
         node=GetSucc(node);
        }
        PrefLogU("WriteConfig: type count", count);
        DEBUG_PRINTF("Prefs: wrote %ld %s object(s)\n",count,CfgTypeNames[i]);
       }
      } else {
       PrefLog("WriteConfig: PRHD FAIL");
       DEBUG_PUTSTR("Prefs: PRHD chunk write failed\n");
      }
     } else {
      PrefLog("WriteConfig: PushChunk FORM FAIL");
      DEBUG_PUTSTR("Prefs: PushChunk FORM failed\n");
     }
     PrefLog("WriteConfig: CloseIFF");
     CloseIFF(iff);
    } else {
     PrefLog("WriteConfig: OpenIFF WRITE FAIL");
     DEBUG_PUTSTR("Prefs: OpenIFF write failed\n");
    }
    /* Close may notify commodity if path is ENV:ToolManager.prefs */
    PrefLog("WriteConfig: Close stream (notify may fire)");
    DEBUG_PUTSTR("Prefs: closing ENV stream\n");
    Close(iff->iff_Stream);
    PrefLog("WriteConfig: stream closed");

    /* Clear execution flag */
    PrefLog("WriteConfig: SetProtection");
    SetProtection(filename,FIBF_EXECUTE);
    PrefLog("WriteConfig: SetProtection done");
   } else {
    PrefLog("WriteConfig: Open MODE_NEWFILE FAIL");
    DEBUG_PUTSTR("Prefs: Open MODE_NEWFILE failed\n");
   }
   PrefLog("WriteConfig: FreeIFF");
   FreeIFF(iff);
  } else {
   PrefLog("WriteConfig: AllocIFF FAIL");
   DEBUG_PUTSTR("Prefs: AllocIFF failed\n");
  }
  PrefLog("WriteConfig: free buffer");
  free(configbuf);
 } else {
  PrefLog("WriteConfig: malloc FAIL");
  DEBUG_PUTSTR("Prefs: malloc config buffer failed\n");
 }
 PrefLogU("WriteConfig: done rc", (ULONG)rc);
 DEBUG_PRINTF("Prefs: WriteConfigFileInner done rc=%ld\n",(ULONG)rc);
 return(rc);
}

/* Copy completed prefs into official ENV: path (WB USE / CLI USE). */
BOOL InstallEnvPrefsFrom(char *source)
{
 if (!EnsurePrefsDir(TMPREFSUSE_DIR)) {
  return(FALSE);
 }
 if (!CopyFile(source,(char *)TMPREFSUSE)) {
  return(FALSE);
 }
 strcpy(PrefsFileName,TMPREFSUSE);
 return(TRUE);
}

/* Write config file (original DICE behaviour: write only; handler reloads
   via ENV notify when the file changes). */
BOOL WriteConfigFile(char *filename)
{
 BOOL rc;

 DEBUG_PRINTF("Prefs: WriteConfigFile('%s')\n",filename ? filename : "(null)");
 rc=WriteConfigFileInner(filename);
 DEBUG_PRINTF("Prefs: WriteConfigFile done rc=%ld\n",(ULONG)rc);
 return(rc);
}

/* Read one config string and correct pointer */
char *GetConfigStr(UBYTE **buf)
{
 UBYTE *s=*buf;
 char *new;
 ULONG len=0;

 while (s + len < ConfigBufferLimit && s[len]) len++;
 len++;

 /* Allocate string buffer */
 if (new=malloc(len)) {
  /* Copy string */
  strncpy(new,(char *)s,len-1);
  new[len-1] = '\0';

  /* Correct pointer */
  *buf+=len;
 }
 return(new);
}

/* Write one config string and correct pointer */
BOOL PutConfigStr(char *s, UBYTE **buf)
{
 /* string valid? */
 if (s) {
  ULONG maxlen = ConfigBufferLimit - *buf;
  if ((LONG)maxlen > 0) {
   ULONG slen;

   /* Calculate string length, limit to remaining space */
   slen = strlen(s);
   if (slen >= maxlen) slen = maxlen - 1;

   /* Copy string to buffer */
   strncpy((char *)*buf,s,slen);
   (*buf)[slen] = '\0';

   /* Correct pointer */
   *buf+=slen+1;
   return(TRUE);
  }
 }
 return(FALSE);
}
