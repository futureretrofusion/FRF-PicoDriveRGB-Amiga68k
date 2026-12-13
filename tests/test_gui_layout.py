#!/usr/bin/env python3
"""Run the real layout calculator on host C, auditing bounds and text widths."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
s = (root / "gui/PicoDriveGUI.c").read_text()
def part(a,b):
    return s[s.index(a):s.index(b,s.index(a))]
code = '#include <stdio.h>\n#include <string.h>\n#include <assert.h>\n'
code += part('static const char *pages[]','static int page=')
code += part('struct Layout {','static int text_width(')
code += part('static int make_layout(','static int open_window(')
code += r'''
static int width(const char *s,int char_w){return strlen(s)*char_w;}
static void audit(int sw,int sh,int fh,int cw,int wide) {
 struct Layout l;
 int p,i,j,label=0,choice=0,tab=0,footer=0,path,browse;
 const char *buttons[]={"Save settings","Reset defaults","Quit","Play Game"};
 for(p=0;p<4;p++){
   char t[40];snprintf(t,sizeof(t),"[ %s ]",pages[p]);
   tab=max2(tab,width(t,cw));footer=max2(footer,width(buttons[p],cw));
   for(i=0;i<6;i++)if(choices[p][i]){
     label=max2(label,width(page_labels[p][i],cw));
     for(j=0;choices[p][i][j];j++)choice=max2(choice,width(choices[p][i][j],cw));
   }
 }
 path=max2(width("ROM file",cw),width("Emulator file",cw));
 browse=max2(width("Browse ROM...",cw),width("Choose emulator...",cw));
 assert(make_layout(&l,sw,sh,fh+4,4,4,fh+4,3,fh,label,path,browse,tab,footer,choice,wide));
 assert(l.left>=4 && l.right<=l.w-4 && l.w<=sw);
 assert(l.path_x-path>=l.left && l.path_x+l.path_w+l.gap<=l.browse_x);
 assert(l.browse_x+l.browse_w<=l.right);
 assert(l.rom_y+l.gh<=l.exe_y && l.exe_y+l.gh<=l.tab_y);
 assert(l.tab_y+l.gh<=l.settings_y);
 assert(l.cycle_x-label>=l.left && l.cycle_x+l.cycle_w<=l.right);
 assert(l.cycle_w>=choice+40);
 assert(l.settings_y+5*l.step+l.gh<=l.footer_y);
 assert(l.footer_y+l.gh+3<=l.h && l.h+fh+6<=sh);
 assert(l.tab_w>=tab+20 && l.footer_w>=footer+20);
 assert(l.left+4*l.tab_w+3*l.gap<=l.right);
 assert(l.left+4*l.footer_w+3*l.gap<=l.right);
 printf("PASS %dx%d font %dx%d: window %dx%d, path %d, cycle %d, tabs %d, footer %d\n",
 sw,sh,cw,fh,l.w,l.h,l.path_w,l.cycle_w,l.tab_w,l.footer_w);
}
int main(void){
 audit(640,256,8,8,0);
 audit(800,600,8,8,1);
 audit(1024,768,12,9,1);
 audit(1280,720,16,10,1);
 {struct Layout l;assert(!make_layout(&l,320,256,12,4,4,12,3,8,184,104,144,120,112,100,0));}
 puts("PASS: all four pages, native and RTG geometry, longest labels, small-screen rejection");
 return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    src=Path(d)/"test.c"; src.write_text(code)
    binary=Path(d)/"test"
    subprocess.run(["cc","-std=c99","-Wall","-Wextra","-Wno-unused-variable","-O2",str(src),"-o",str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
