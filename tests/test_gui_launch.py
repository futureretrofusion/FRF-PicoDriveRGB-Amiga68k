#!/usr/bin/env python3
"""Exercise the actual launcher command generator using a host C compiler."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
s = (root / "gui/PicoDriveGUI.c").read_text()
def part(a,b):
    return s[s.index(a):s.index(b,s.index(a))]
code = '#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n#include <assert.h>\n'
code += part('static const char *pages[]','static int page=')
code += part('static char rom[512]','static struct Screen *screen;')
code += part('static void defaults(void)','static void get_string(')
code += part('static const char *getoptname','static void message(const char *msg) {')
code += part('static int build_command','static int path_exists')
code += r'''
int main(void) {
 char cmd[2048],small[16];
 int p,o,v,count=0;
 strcpy(exe,"Work:Emulators/Pico Drive");
 strcpy(rom,"Work:ROMs/OutRun Japan.md");
 defaults();
 assert(build_command(cmd,sizeof(cmd)));
 puts(cmd);
 assert(strstr(cmd,"--output=ham6"));
 assert(strstr(cmd,"--scale=2"));
 assert(!strstr(cmd,"--window"));
 for(p=0;p<4;p++)for(o=0;o<6;o++) {
   if(!choices[p][o])continue;
   for(v=0;choices[p][o][v];v++) {
     defaults();
     values[p][o]=v;
     if(p==0&&o==4)values[0][0]=5;
     assert(build_command(cmd,sizeof(cmd)));
     if(p==0&&o==4)assert((strstr(cmd," --window")!=NULL)==v);
     else if(p==2&&o==3)assert((strstr(cmd," --joydebug")!=NULL)==v);
     else if(p==3&&o==0)assert((strstr(cmd," --nosound")!=NULL)==!v);
     else {
       char opt[128];
       snprintf(opt,sizeof(opt),"--%s=%s",getoptname(p,o),getoptvalue(p,o));
       assert(strstr(cmd,opt));
     }
     count++;
   }
 }
 defaults();
 values[0][4]=1;
 assert(build_command(cmd,sizeof(cmd))&&!strstr(cmd," --window"));
 strcpy(rom,"Work:ROMs/A*B\"C.md");
 assert(build_command(cmd,sizeof(cmd))&&strstr(cmd,"A**B*\"C.md"));
 assert(!build_command(small,sizeof(small)));
 strcpy(rom,"Bad\npath");
 assert(!build_command(cmd,sizeof(cmd)));
 rom[0]=0;
 assert(!build_command(cmd,sizeof(cmd)));
 printf("PASS: %d setting choices, default command, RTG window guard, path quoting, bounds, empty ROM\n",count);
 return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    src=Path(d)/"test.c"
    src.write_text(code)
    binary=Path(d)/"test"
    subprocess.run(["cc","-std=c99","-Wall","-Wextra","-Wno-unused-variable","-O2",str(src),"-o",str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
