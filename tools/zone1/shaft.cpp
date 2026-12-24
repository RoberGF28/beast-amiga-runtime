#include "amiga.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
static Amiga m;static Scene sc;
int main(int c,char**v){std::ifstream f(v[1],std::ios::binary);std::vector<uint8_t>d{std::istreambuf_iterator<char>(f),{}};m.loadState(d);m.scene=&sc;m.drawing=false;FILE*o=fopen(v[2],"wb");for(int i=0;i<2000&&!m.halted;i++){m.joy=2;m.runFrame();m.sound.clear();if(i%10)continue;for(int y=44;y<244;y++){auto&l=sc.line[y];fputc(l.on,o);fputc(l.con1&15,o);fputc((l.pf[0]>=0x67fa0),o);for(int q=1;q<8;q++){fputc(l.color[q]>>8,o);fputc(l.color[q],o);}for(int p=0;p<3;p++)for(int k=0;k<42;k++)fputc(m.ram[(l.pf[0]+p*0x41a0+k)&0x7ffff],o);}}fclose(o);}
