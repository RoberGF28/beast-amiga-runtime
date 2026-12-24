// dump STATE frames joy out : per line info, fb and ram of one frame
#include "amiga.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
static Amiga m; static Scene sc;
int main(int c,char**v){std::ifstream f(v[1],std::ios::binary);std::vector<uint8_t>d{std::istreambuf_iterator<char>(f),{}};if(!m.loadState(d))return 1;m.scene=&sc;int n=atoi(v[2]);for(int i=0;i<n;i++){m.poke16(0x382cc,20);m.joy=atoi(v[3]);sc.blits.clear();m.runFrame();m.sound.clear();}
 std::string o=v[4];FILE*L=fopen((o+".txt").c_str(),"w");for(int y=0;y<313;y++){auto&l=sc.line[y];if(!l.on)continue;fprintf(L,"%d %05x %05x %04x %04x",y,l.pf[0],l.pf[1],l.con1,l.con2);for(int i=0;i<32;i++)fprintf(L," %03x",l.color[i]);for(auto&s:l.sprite)fprintf(L," %d,%d,%d,%d,%d,%05x",s.on,s.attached,s.x,s.row,s.height,s.start);fprintf(L,"\n");}
 fprintf(L,"map %05x diw %04x %04x ddf %04x %04x mod %d %d buf %05x\n",m.peek32(0x382be),m.diwstrt,m.diwstop,m.ddfstrt,m.ddfstop,m.bplmod[0],m.bplmod[1],m.peek32(0x37b04));fclose(L);
 std::ofstream(o+".fb",std::ios::binary).write((char*)m.fb.data(),m.fb.size()*4);std::ofstream(o+".ram",std::ios::binary).write((char*)m.ram,m.CHIP);}
