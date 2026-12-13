/* FRF PicoDriveGUI v0.3 - separate native AmigaOS 3.x GadTools launcher.
 * Build: m68k-amigaos-gcc -mcrt=clib2 -m68020 -O2 ... -o PicoDriveGUI
 * No ROMs distributed. Preferences are saved beside launcher if writable.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <exec/types.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/text.h>
#include <dos/dos.h>
#include <dos/dostags.h>
#include <libraries/gadtools.h>
#include <libraries/asl.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <proto/asl.h>
#include <proto/dos.h>

#define MAXCMD 2048
enum {ID_ROM=2, ID_BROWSE, ID_EXE, ID_EXEBROWSE,
      ID_TAB0=10, ID_TAB1, ID_TAB2, ID_TAB3,
      ID_OPT0=20, ID_OPT1, ID_OPT2, ID_OPT3, ID_OPT4, ID_OPT5,
      ID_RUN=80, ID_SAVE, ID_DEFAULT, ID_QUIT};
static const char *pages[]={"Video","Performance","Controllers","Audio",NULL};
static const char *out[]={"HAM6","HAM8","AGA 64","AGA 128","AGA 256","RTG",NULL};
static const char *rtgmode[]={"Native","1280x720",NULL};
static const char *scale[]={"Auto","1x","2x","3x","4x",NULL};
static const char *scan[]={"Off","25%","50%","75%",NULL};
static const char *yesno[]={"Off","On",NULL};
static const char *renderer[]={"Accurate","Good","Fast",NULL};
static const char *frameskip[]={"Off","Auto","Manual",NULL};
static const char *threshold[]={"20","25","33","40","50","60",NULL};
static const char *pad[]={"3 buttons","6 buttons",NULL};
static const char *joymode[]={"Auto","Direct","Lowlevel","Gameport",NULL};
static const char *joyport[]={"Port 2","Port 1",NULL};
static const char *audiorate[]={"44100 Hz","22050 Hz",NULL};
static const char *page_labels[4][6]={
 {"Display mode","RTG resolution","Integer scaling","Scanline strength","RTG windowed","HAM6 double buffer"},
 {"Rendering quality","Frame skipping","Frameskip threshold (%)","ARM coprocessor",NULL,NULL},
 {"Mega Drive controller","Joystick input method","Amiga joystick port","Joystick diagnostics",NULL,NULL},
 {"Sound output","Audio sample rate",NULL,NULL,NULL,NULL}
};
static const char **choices[4][6]={
 {out,rtgmode,scale,scan,yesno,yesno},
 {renderer,frameskip,threshold,yesno,NULL,NULL},
 {pad,joymode,joyport,yesno,NULL,NULL},
 {yesno,audiorate,NULL,NULL,NULL,NULL}
};
static int values[4][6]={{0,0,2,0,0,0},{0,0,2,1,0,0},{0,0,0,0,0,0},{1,0,0,0,0,0}};
static int page=0,done=0;
static char rom[512]="",exe[512]="PicoDriveRGB_v0.2.21_JOYFIX";
static struct Screen *screen;
static struct Window *win;
static struct Gadget *gadgets,*g[100];
static APTR visual;
struct Library *GadToolsBase,*AslBase;
struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;
static struct NewGadget ng;
/* Do not inherit a large or nonstandard Workbench font for small gadgets. */
static struct TextAttr gui_font={(STRPTR)"topaz.font",8,0,0};
static struct TextAttr *active_font=&gui_font;
static struct TextFont *fallback_font;
static struct RastPort measure_rp;
static char tab_captions[4][40];
static char window_title[96];

static void defaults(void) {
 static const int initial[4][6]={{0,0,2,0,0,0},{0,0,2,1,0,0},{0,0,0,0,0,0},{1,0,0,0,0,0}};
 memcpy(values,initial,sizeof(values));
}
static void get_string(unsigned id,char *dst,size_t cap) {
 if(g[id] && ((struct StringInfo *)g[id]->SpecialInfo)) {
    const char *s=(const char *)((struct StringInfo *)g[id]->SpecialInfo)->Buffer;
    if(s) {strncpy(dst,s,cap-1);dst[cap-1]=0;}
 }
}
static void capture_paths(void) {
 get_string(ID_ROM,rom,sizeof(rom));
 get_string(ID_EXE,exe,sizeof(exe));
}
static void close_window(void) {
 if(win) {CloseWindow(win);win=NULL;}
 if(gadgets) {FreeGadgets(gadgets);gadgets=NULL;}
 memset(g,0,sizeof(g));
}
static struct Gadget *add(unsigned kind,unsigned id,int x,int y,int w,int h,
                          const char *label,const char **items,int active,const char *initial,
                          struct Gadget *prev) {
 memset(&ng,0,sizeof(ng));
 ng.ng_LeftEdge=x;ng.ng_TopEdge=y;ng.ng_Width=w;ng.ng_Height=h;
 ng.ng_GadgetText=(UBYTE *)label;ng.ng_TextAttr=active_font;
 ng.ng_GadgetID=id;
 ng.ng_Flags=(kind==BUTTON_KIND)?PLACETEXT_IN:PLACETEXT_LEFT;
 ng.ng_VisualInfo=visual;
 if(kind==CYCLE_KIND)
     g[id]=CreateGadget(kind,prev,&ng,GTCY_Labels,items,GTCY_Active,active,TAG_DONE);
 else if(kind==STRING_KIND)
     g[id]=CreateGadget(kind,prev,&ng,GTST_String,initial,GTST_MaxChars,511,TAG_DONE);
 else
     g[id]=CreateGadget(kind,prev,&ng,TAG_DONE);
 return g[id];
}
/* All rectangles are window-relative. The measured title/borders are
 * accounted for once; no controls extend into the window frame. */
struct Layout {
 int w,h,left,right,top,gh,step,rom_y,exe_y,tab_y,settings_y,footer_y;
 int path_x,path_w,browse_x,browse_w,tab_w,cycle_x,cycle_w,footer_w,gap;
};
static int max2(int a,int b){return a>b?a:b;}
static int text_width(const char *s) {
 return TextLength(&measure_rp,(STRPTR)s,(ULONG)strlen(s));
}
static int make_layout(struct Layout *l,int sw,int sh,int bar,int bl,int br,
                       int bt,int bb,int font_h,int label_w,int path_label_w,
                       int browse_caption_w,int tab_caption_w,int footer_caption_w,
                       int choice_w,int wide) {
 int available,margin=wide?20:12;
 memset(l,0,sizeof(*l));
 l->w=wide?820:620;
 if(l->w>sw-8)l->w=sw-8;
 l->left=bl+margin;l->right=l->w-br-margin;
 l->top=bt+ (wide?12:5);
 l->gap=wide?12:8;
 l->gh=max2(16,font_h+(wide?12:8));
 l->step=l->gh+(wide?8:3);
 l->rom_y=l->top;l->exe_y=l->rom_y+l->step;
 l->tab_y=l->exe_y+l->step+(wide?8:3);
 l->settings_y=l->tab_y+l->gh+(wide?16:7);
 l->footer_y=l->settings_y+6*l->step+(wide?12:4);
 l->h=l->footer_y+l->gh+bb+(wide?12:5);
 available=l->right-l->left;
 l->browse_w=max2(wide?190:154,browse_caption_w+24);
 l->browse_x=l->right-l->browse_w;
 l->path_x=l->left+path_label_w+12;
 l->path_w=l->browse_x-l->gap-l->path_x;
 l->tab_w=(available-3*l->gap)/4;
 l->cycle_x=l->left+label_w+16;
 l->cycle_w=l->right-l->cycle_x;
 l->footer_w=(available-3*l->gap)/4;
 return l->w>=600 && l->h+bar+2<=sh &&
        l->path_w>=180 && l->tab_w>=tab_caption_w+20 &&
        l->cycle_w>=choice_w+40 && l->footer_w>=footer_caption_w+20;
}
static int open_window(void) {
 int i,j,k,wide,ok,label_w,path_label_w,browse_w,tab_w,footer_w,choice_w;
 int bt,bb,bl,br,bar;
 struct Layout l;
 struct Gadget *tail;
 static const char *footer[]={"Save settings","Reset defaults","Quit","Play Game"};
 wide=(screen->Width>=800 && screen->Height>=400);
 /* Use the desktop font on roomy RTG screens, otherwise known Topaz 8.
  * Measure the exact font used by GadTools before choosing dimensions. */
 for(;;) {
   active_font=&gui_font;
   measure_rp=screen->RastPort;
   if(wide && screen->Font && screen->RastPort.Font &&
      screen->RastPort.Font->tf_YSize<=16) {
      active_font=screen->Font;
   } else SetFont(&measure_rp,fallback_font);
   label_w=choice_w=tab_w=footer_w=0;
   for(i=0;i<4;i++) {
      snprintf(tab_captions[i],sizeof(tab_captions[i]),i==page?"[ %s ]":"%s",pages[i]);
      {char longest[40];snprintf(longest,sizeof(longest),"[ %s ]",pages[i]);
       tab_w=max2(tab_w,text_width(longest));}
      footer_w=max2(footer_w,text_width(footer[i]));
      for(j=0;j<6;j++)if(choices[i][j]) {
         label_w=max2(label_w,text_width(page_labels[i][j]));
         for(k=0;choices[i][j][k];k++)
            choice_w=max2(choice_w,text_width(choices[i][j][k]));
      }
   }
   path_label_w=max2(text_width("ROM file"),text_width("Emulator file"));
   browse_w=max2(text_width("Browse ROM..."),text_width("Choose emulator..."));
   bar=screen->BarHeight+1;
   bt=screen->WBorTop+(screen->Font?screen->Font->ta_YSize:8)+1;
   bb=screen->WBorBottom;bl=screen->WBorLeft;br=screen->WBorRight;
   ok=make_layout(&l,screen->Width,screen->Height,bar,bl,br,bt,bb,
       measure_rp.Font->tf_YSize,label_w,path_label_w,browse_w,tab_w,footer_w,choice_w,wide);
   if(ok || !wide)break;
   wide=0;
 }
 if(!ok){puts("PicoDriveGUI: use a 640x256 or larger Workbench screen.");return 0;}
 memset(g,0,sizeof(g));
 gadgets=NULL;
 tail=CreateContext(&gadgets);
 if(!tail)goto fail;
 tail=add(STRING_KIND,ID_ROM,l.path_x,l.rom_y,l.path_w,l.gh,"ROM file",NULL,0,rom,tail);
 if(!tail)goto fail;
 tail=add(BUTTON_KIND,ID_BROWSE,l.browse_x,l.rom_y,l.browse_w,l.gh,"Browse ROM...",NULL,0,NULL,tail);
 if(!tail)goto fail;
 tail=add(STRING_KIND,ID_EXE,l.path_x,l.exe_y,l.path_w,l.gh,"Emulator file",NULL,0,exe,tail);
 if(!tail)goto fail;
 tail=add(BUTTON_KIND,ID_EXEBROWSE,l.browse_x,l.exe_y,l.browse_w,l.gh,"Choose emulator...",NULL,0,NULL,tail);
 if(!tail)goto fail;
 for(i=0;i<4;i++) {
   tail=add(BUTTON_KIND,ID_TAB0+i,l.left+i*(l.tab_w+l.gap),l.tab_y,l.tab_w,l.gh,
            tab_captions[i],NULL,0,NULL,tail);
   if(!tail)goto fail;
 }
 for(i=0;i<6;i++) {
   if(!choices[page][i])continue;
   tail=add(CYCLE_KIND,ID_OPT0+i,l.cycle_x,l.settings_y+i*l.step,l.cycle_w,l.gh,
            page_labels[page][i],choices[page][i],values[page][i],NULL,tail);
   if(!tail)goto fail;
 }
 {const int ids[]={ID_SAVE,ID_DEFAULT,ID_QUIT,ID_RUN};
 for(i=0;i<4;i++) {
   tail=add(BUTTON_KIND,ids[i],l.left+i*(l.footer_w+l.gap),l.footer_y,l.footer_w,l.gh,
            footer[i],NULL,0,NULL,tail);
   if(!tail)goto fail;
 }}
 snprintf(window_title,sizeof(window_title),"PicoDriveGUI v0.3 - %s",pages[page]);
 win=OpenWindowTags(NULL,WA_Left,(screen->Width-l.w)/2,
        WA_Top,bar+(screen->Height-bar-l.h)/2,WA_Width,l.w,WA_Height,l.h,
        WA_Title,window_title,WA_PubScreen,screen,WA_Gadgets,gadgets,
        WA_IDCMP,IDCMP_CLOSEWINDOW|IDCMP_GADGETUP|IDCMP_REFRESHWINDOW,
        WA_Flags,WFLG_CLOSEGADGET|WFLG_DRAGBAR|WFLG_DEPTHGADGET|WFLG_ACTIVATE|
                 WFLG_SIMPLE_REFRESH,TAG_DONE);
 if(!win)goto fail;
 /* Verify the real Intuition borders, not just our preflight estimate. */
 if(l.top<win->BorderTop || l.left<win->BorderLeft ||
    l.right>win->Width-win->BorderRight ||
    l.footer_y+l.gh>win->Height-win->BorderBottom) {
    puts("PicoDriveGUI: actual window borders exceed layout budget.");
    goto fail;
 }
 GT_RefreshWindow(win,NULL);
 return 1;
fail:
 close_window();return 0;
}
static void refresh(void) {capture_paths();close_window();if(!open_window())done=1;}
static void message(const char *msg);
static void browse(int id) {
 struct FileRequester *req;
 char path[512];
 int selected=0;
 const char *cur=(id==ID_ROM)?rom:exe;
 const char *slash=strrchr(cur,'/');
 const char *colon=strrchr(cur,':');
 const char *last=slash;
 if(colon && (!last || colon>last))last=colon;
 size_t len=last?(size_t)(last-cur+1):0;
 char drawer[512];
 if(len>=sizeof(drawer))len=sizeof(drawer)-1;
 memcpy(drawer,cur,len);drawer[len]=0;
 req=(struct FileRequester *)AllocAslRequestTags(ASL_FileRequest,TAG_DONE);
 if(!req){message("Cannot open file requester.");return;}
 if(AslRequestTags(req,ASLFR_Window,win,ASLFR_TitleText,id==ID_ROM?"Select Mega Drive ROM":"Select PicoDriveRGB executable",
          ASLFR_InitialDrawer,drawer,ASLFR_InitialFile,last?last+1:cur,
          ASLFR_DoPatterns,FALSE,TAG_DONE)) {
   const char *d=(const char *)req->fr_Drawer,*f=(const char *)req->fr_File;
   size_t n=strlen(d);
   int written=snprintf(path,sizeof(path),"%s%s%s",d,(n && d[n-1]!=':' && d[n-1]!='/')?"/":"",f);
   if(written<0 || written>=(int)sizeof(path)){FreeAslRequest(req);message("Selected path is too long.");return;}
   if(id==ID_ROM) {strncpy(rom,path,sizeof(rom)-1);rom[sizeof(rom)-1]=0;}
   else {strncpy(exe,path,sizeof(exe)-1);exe[sizeof(exe)-1]=0;}
   selected=1;
 }
 FreeAslRequest(req);
 if(selected){close_window();if(!open_window())done=1;}
}
static const char *getoptname(int p,int o) {
 static const char *names[4][6]={
  {"output","rtg-mode","scale","scanlines","window","dbuf"},
  {"renderer","frameskip","threshold","frfcp",NULL,NULL},
  {"pad","joyinput","joyport","joydebug",NULL,NULL},
  {"sound","audio-rate",NULL,NULL,NULL,NULL}};
 return names[p][o];
}
static const char *getoptvalue(int p,int o) {
 static const char *outs[]={"ham6","ham8","aga64","aga128","aga256","rtg"};
 static const char *modes[]={"native","720p"};
 static const char *scales[]={"auto","1","2","3","4"};
 static const char *scans[]={"0","25","50","75"};
 static const char *yn[]={"off","on"};
 static const char *renders[]={"accurate","good","fast"};
 static const char *skips[]={"off","auto","manual"};
 static const char *thres[]={"20","25","33","40","50","60"};
 static const char *pads[]={"3","6"};
 static const char *joys[]={"auto","direct","lowlevel","gameport"};
 static const char *ports[]={"2","1"};
 static const char *rates[]={"44100","22050"};
 int v=values[p][o];
 if(p==0) {switch(o){case 0:return outs[v];case 1:return modes[v];case 2:return scales[v];case 3:return scans[v];default:return yn[v];}}
 if(p==1) {switch(o){case 0:return renders[v];case 1:return skips[v];case 2:return thres[v];default:return yn[v];}}
 if(p==2) {switch(o){case 0:return pads[v];case 1:return joys[v];case 2:return ports[v];default:return yn[v];}}
 return o==0?yn[v]:rates[v];
}
static int append(char *cmd,size_t cap,const char *s) {
 size_t n=strlen(cmd),m=strlen(s);
 if(n>=cap || m>=cap-n)return 0;
 memcpy(cmd+n,s,m+1);return 1;
}
static int quote(char *cmd,size_t cap,const char *arg) {
 const unsigned char *p=(const unsigned char *)arg;
 if(!append(cmd,cap,"\""))return 0;
 while(*p) {
   char a[4]={0};
   if(*p=='\n'||*p=='\r')return 0;
   /* AmigaDOS quoted strings: '*' escapes quotes and '*' itself. */
   if(*p=='"'||*p=='*'){a[0]='*';a[1]=*p++;}else {a[0]=*p++;}
   if(!append(cmd,cap,a))return 0;
 }
 return append(cmd,cap,"\"");
}
static void message(const char *msg) {
 struct EasyStruct es={sizeof(struct EasyStruct),0,(STRPTR)"PicoDriveGUI",(STRPTR)msg,(STRPTR)"OK"};
 EasyRequestArgs(win,&es,NULL,NULL);
}
static int build_command(char *cmd,size_t cap) {
 char tmp[96];
 int p,o;
 if(!cap||!rom[0]||!exe[0])return 0;
 cmd[0]=0;
 if(!quote(cmd,cap,exe))return 0;
 for(p=0;p<4;p++)for(o=0;o<6;o++) {
    if(!getoptname(p,o))continue;
    if((p==0&&o==4)||(p==2&&o==3)||(p==3&&o==0)) {
       if((p==0&&o==4&&values[p][o]&&values[0][0]==5)||(p==2&&o==3&&values[p][o])||
          (p==3&&o==0&&!values[p][o])) {
          const char *flag=p==0?" --window":p==2?" --joydebug":" --nosound";
          if(!append(cmd,cap,flag))return 0;
       }
    } else {
       snprintf(tmp,sizeof(tmp)," --%s=%s",getoptname(p,o),getoptvalue(p,o));
       if(!append(cmd,cap,tmp))return 0;
    }
 }
 return append(cmd,cap," ")&&quote(cmd,cap,rom);
}
static int path_exists(const char *path) {
 BPTR lock=Lock((STRPTR)path,ACCESS_READ);
 struct FileInfoBlock *fib;
 int ok=0;
 if(!lock)return 0;
 fib=(struct FileInfoBlock *)AllocDosObject(DOS_FIB,NULL);
 if(fib) {
   ok=Examine(lock,fib)&&fib->fib_DirEntryType<0;
   FreeDosObject(DOS_FIB,fib);
 }
 UnLock(lock);return ok;
}
static void launch(void) {
 char cmd[MAXCMD];
 LONG result;
 BPTR in=Input(),outfh=Output(),console=0;
 capture_paths();
 if(!rom[0]){message("Click Browse ROM and choose a Mega Drive game first.");return;}
 if(!path_exists(rom)){message("ROM file not found. Click Browse ROM to choose it again.");return;}
 if(!exe[0]||!path_exists(exe)){message("Emulator file not found. Click Choose emulator and select PicoDriveRGB.");return;}
 if(!build_command(cmd,sizeof(cmd))){message("Invalid or too long ROM/emulator path.");return;}
 /* Workbench launch needs real DOS streams, even without a parent CLI. */
 if(!Cli() || !in || !outfh) {
   console=Open((STRPTR)"CON:0/20/600/100/PicoDrive game/AUTO/CLOSE",MODE_NEWFILE);
   if(!console){message("Cannot open the PicoDrive console.");return;}
   in=outfh=console;
 }
 close_window();
 printf("[PicoDriveGUI] launching: %s\n",cmd);
 fflush(stdout);
 result=SystemTags((STRPTR)cmd,SYS_Input,in,SYS_Output,outfh,
                   SYS_Asynch,FALSE,TAG_DONE);
 if(console)Close(console);
 printf("[PicoDriveGUI] emulator exit status: %ld\n",(long)result);
 if(!open_window())done=1;
 else if(result!=0)message("PicoDrive exited with an error. Check the ROM, emulator and Shell output.");
}
static const char *prefs="PROGDIR:PicoDriveGUI.prefs";
static void default_exe_path(void) {
 char dir[512];BPTR lock=GetProgramDir();
 if(lock && NameFromLock(lock,(STRPTR)dir,sizeof(dir)) &&
    AddPart((STRPTR)dir,(STRPTR)"PicoDriveRGB_v0.2.21_JOYFIX",sizeof(dir))) {
   strcpy(exe,dir);
 }
}
static void save(void) {
 FILE *f;int p,o;
 capture_paths();
 f=fopen(prefs,"w");
 if(!f){message("Cannot write PicoDriveGUI.prefs beside the launcher.");return;}
 fprintf(f,"PicoDriveGUI 1\n%s\n%s\n",rom,exe);
 for(p=0;p<4;p++){for(o=0;o<6;o++)fprintf(f,"%d ",values[p][o]);fputc('\n',f);}
 fclose(f);message("Preferences saved to PicoDriveGUI.prefs");
}
static void load(void) {
 FILE *f=fopen(prefs,"r");char line[512];int p,o;
 if(!f)return;
 if(!fgets(line,sizeof(line),f)||strncmp(line,"PicoDriveGUI 1",14)){fclose(f);return;}
 if(fgets(rom,sizeof(rom),f))rom[strcspn(rom,"\r\n")]=0;
 if(fgets(exe,sizeof(exe),f))exe[strcspn(exe,"\r\n")]=0;
 for(p=0;p<4;p++) {
   if(!fgets(line,sizeof(line),f))break;
   {char *s=line;for(o=0;o<6;o++){int v;char *end;
       v=(int)strtol(s,&end,10);if(s==end)break;
       if(v>=0 && choices[p][o]) {
          int max=0;while(choices[p][o][max])max++;
          if(v<max)values[p][o]=v;
       }
       s=end;
   }}
 }
 fclose(f);
}
int main(void) {
 ULONG signal;
 struct IntuiMessage *im;
 int i;
 if(!(IntuitionBase=(struct IntuitionBase *)OpenLibrary("intuition.library",37)))return 20;
 if(!(GadToolsBase=OpenLibrary("gadtools.library",37))){CloseLibrary((struct Library *)IntuitionBase);return 20;}
 if(!(AslBase=OpenLibrary("asl.library",37))){CloseLibrary(GadToolsBase);CloseLibrary((struct Library *)IntuitionBase);return 20;}
 screen=LockPubScreen(NULL);
 if(!screen){CloseLibrary(AslBase);CloseLibrary(GadToolsBase);CloseLibrary((struct Library *)IntuitionBase);return 20;}
 visual=GetVisualInfoA(screen,NULL);
 if(!visual){UnlockPubScreen(NULL,screen);CloseLibrary(AslBase);CloseLibrary(GadToolsBase);CloseLibrary((struct Library *)IntuitionBase);return 20;}
 GfxBase=(struct GfxBase *)OpenLibrary("graphics.library",37);
 if(!GfxBase){FreeVisualInfo(visual);UnlockPubScreen(NULL,screen);CloseLibrary(AslBase);CloseLibrary(GadToolsBase);CloseLibrary((struct Library *)IntuitionBase);return 20;}
 fallback_font=OpenFont(&gui_font);
 if(!fallback_font){CloseLibrary((struct Library *)GfxBase);FreeVisualInfo(visual);UnlockPubScreen(NULL,screen);CloseLibrary(AslBase);CloseLibrary(GadToolsBase);CloseLibrary((struct Library *)IntuitionBase);return 20;}
 default_exe_path();
 load();
 if(!path_exists(exe))default_exe_path();
 if(!open_window()){message("Cannot open launcher. Use a 640x256 or larger Workbench screen.");done=1;}
 while(!done && win) {
   signal=Wait(1UL<<win->UserPort->mp_SigBit);
   (void)signal;
   while(win && (im=GT_GetIMsg(win->UserPort))) {
      ULONG cls=im->Class;
      UWORD code=im->Code;
      UWORD id=(cls==IDCMP_GADGETUP && im->IAddress)?((struct Gadget *)im->IAddress)->GadgetID:0;
      GT_ReplyIMsg(im);
      if(cls==IDCMP_CLOSEWINDOW){done=1;break;}
      if(cls==IDCMP_REFRESHWINDOW){GT_BeginRefresh(win);GT_EndRefresh(win,TRUE);continue;}
      if(cls!=IDCMP_GADGETUP)continue;
      if(id>=ID_TAB0&&id<=ID_TAB3) {
         if(page!=(int)(id-ID_TAB0)){page=id-ID_TAB0;refresh();break;}
         continue;
      }
      if(id>=ID_OPT0&&id<=ID_OPT5) {
         i=(int)id-ID_OPT0;
         if(choices[page][i]) {
            int count=0;while(choices[page][i][count])count++;
            if(code<count)values[page][i]=(int)code;
         }
      }
      if(id==ID_BROWSE||id==ID_EXEBROWSE){capture_paths();browse(id);break;}
      if(id==ID_RUN){launch();break;}
      if(id==ID_SAVE)save();
      if(id==ID_DEFAULT){capture_paths();defaults();refresh();break;}
      if(id==ID_QUIT){done=1;break;}
   }
 }
 close_window();
 CloseFont(fallback_font);
 CloseLibrary((struct Library *)GfxBase);
 FreeVisualInfo(visual);
 UnlockPubScreen(NULL,screen);
 CloseLibrary(AslBase);
 CloseLibrary(GadToolsBase);
 CloseLibrary((struct Library *)IntuitionBase);
 return 0;
}
