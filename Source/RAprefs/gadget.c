/*
 * gadget.c  V2.1
 *
 * gadget handling
 *
 * (c) 1990-1993 Stefan Becker
 */

#include "ToolManagerConf.h"

static struct TagItem GlobalTags[]={GT_Underscore, '_',
                                    TAG_MORE};

/* Create a gadget list from a GadgetData array */
struct Gadget *CreateGadgetList(struct GadgetData *gdata, ULONG maxgad)
{
 struct Gadget *gl,*g;

 /* Create GadTools gadget context */
 gl=NULL;
 if (g=CreateContext(&gl)) {
  struct GadgetData *gd=gdata;
  ULONG i;

  for (i=0; i<maxgad; i++, gd++) {

   DEBUG_PRINTF("i: %ld\n",i);

   /* Set NewGadget values */
   NewGadget.ng_LeftEdge=gd->left;
   NewGadget.ng_TopEdge=gd->top;
   NewGadget.ng_Width=gd->width;
   NewGadget.ng_Height=gd->height;
   NewGadget.ng_GadgetText=gd->name;
   NewGadget.ng_GadgetID=i;
   NewGadget.ng_Flags=gd->flags;

   /* Tags supplied? */
   if (gd->tags) {
    /* Yes. Add array */
    GlobalTags[1].ti_Tag=TAG_MORE;
    GlobalTags[1].ti_Data=(ULONG) gd->tags;
   } else
    /* No. Truncate array */
    GlobalTags[1].ti_Tag=TAG_DONE;

   /* Create gadget */
   if (!(g=CreateGadgetA(gd->type,g,&NewGadget,GlobalTags))) break;

   /* Save gadget pointer */
   gd->gadget=g;
  }

  /* All OK. */
  if (g) return(gl);

  /* Couldn't create a gadget */
  FreeGadgets(gl);
 }

 /* Call failed */
 return(NULL);
}

/* Disable a gadget */
void DisableGadget(struct Gadget *g, struct Window *w, BOOL disable)
{
 GT_SetGadgetAttrs(g,w,NULL,GA_Disabled,disable,TAG_DONE);
}

/* Duplicate a string gadget buffer */
char *DuplicateBuffer(struct Gadget *gadget)
{
 char *buf=((struct StringInfo *) gadget->SpecialInfo)->Buffer;
 ULONG len=strlen(buf);

 /* Buffer not empty? */
 if (len) {
  char *s;

  /* Allocate memory for new string */
  if (s=malloc(len+1)) {
   /* Copy string */
   strcpy(s,buf);
   return(s);
  } else
   /* Couldn't allocate memory */
   return((char *)-1);
 }

 /* Buffer empty */
 return(NULL);
}

/*
 * Pixel width of a GadTools label for the UI font in TmpRastPort.
 * Same idea as gtlayout.library/LT_LabelWidth: ignore '_' (underscore
 * is only a keyboard shortcut marker and is not drawn) and, if the
 * label contains newlines, return the width of the widest line.
 */
ULONG LabelWidth(char *label)
{
 ULONG start,len,cnt,width,maxwidth,underscore;
 struct RastPort *rp;

 if (!label) return(0);

 rp=&TmpRastPort;
 start=0;
 maxwidth=0;
 underscore=0;
 cnt=0;
 len=0;

 while (label[len]) {
  if (label[len]=='_') {
   if (!underscore) underscore=TextLength(rp,"_",1);
   cnt+=underscore;
  }

  if (label[len]=='\n') {
   if (len>start)
    width=TextLength(rp,&label[start],len-start)-cnt;
   else
    width=0;
   cnt=0;
   start=len+1;
   if (width>maxwidth) maxwidth=width;
  }
  len++;
 }

 if (len>start)
  width=TextLength(rp,&label[start],len-start)-cnt;
 else
  width=0;
 if (width>maxwidth) maxwidth=width;

 return(maxwidth);
}

/* Find '_' character in gadget text */
char FindVanillaKey(char *gadtext)
{
 unsigned char *cp; /* unsigned is important for the toupper() macro! */

 /* Scan gadget text */
 if (cp=strchr(gadtext,'_'))
  /* Underscore found, return next character */
  return((char)toupper(*(cp+1)));
 else
  /* No underscore found, return dummy character */
  return((char)1);
}

/* Match a given vanilla key with the key array */
ULONG MatchVanillaKey(unsigned char key, char *array)
{
 char *cp;

 /* Scan array */
 if (cp=strchr(array,toupper(key)))
  /* Key found, return index */
  return((ULONG)(cp-array));
 else
  /* Key not found, return illegal value */
  return((ULONG)-1);
}

/*
 * ReAction counterpart of DuplicateBuffer(): copy the contents of a
 * string.gadget. Same contract as the GadTools version so the edit windows
 * store identical data: NULL for an empty field (field is then omitted from
 * the prefs file), (char *)-1 when out of memory or no gadget.
 */
char *DuplicateRAString(Object *strObj)
{
 STRPTR p;
 char *s;

 if (!strObj) return((char *)-1);

 p=NULL;
 GetAttr(STRINGA_TextVal,strObj,(ULONG *)&p);
 if (!p || !*p) return(NULL);

 if (s=malloc(strlen(p)+1)) {
  strcpy(s,p);
  return(s);
 }
 return((char *)-1);
}

/* Intuition window of an open ReAction window object, or NULL */
struct Window *GetRAWindow(Object *winObj)
{
 struct Window *w;

 w=NULL;
 if (winObj) GetAttr(WINDOW_Window,winObj,(ULONG *)&w);
 return(w);
}

/*
 * Activate a string/integer gadget inside a ReAction layout (the layout.gadget
 * equivalent of ActivateGadget(); needs the root layout of the window).
 */
void ActivateRAGadget(Object *layout, Object *winObj, Object *gadObj)
{
 struct Window *w;

 if (layout && gadObj && (w=GetRAWindow(winObj)))
  ActivateLayoutGadget((struct Gadget *)layout,w,NULL,(ULONG)gadObj);
}

/*
 * Set one attribute of a gadget in a ReAction window. SetGadgetAttrs() with
 * the window pointer makes the gadget redraw; plain SetAttrs() does not.
 */
void SetRAGadgetAttr(Object *winObj, Object *gadObj, ULONG tag, ULONG data)
{
 if (gadObj)
  SetGadgetAttrs((struct Gadget *)gadObj,GetRAWindow(winObj),NULL,
                 tag,data,TAG_END);
}
