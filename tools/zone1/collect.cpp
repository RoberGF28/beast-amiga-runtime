// col2 STATE frames seed out mode : exports sprite groups and blitted objects as raw RGBA
#include "amiga.h"
#include "ident.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <algorithm>
#include <set>
#include <string>
static Amiga m; static Scene sc;
static uint64_t hs(int y,int c,int h,uint64_t s){for(int k=0;k<h;k++)if(y+k<313){auto&d=sc.line[y+k].sprite[c].data;s=hashAdd(hashAdd(s,d[0]),d[1]);}return s;}
int main(int c,char**v){std::ifstream f(v[1],std::ios::binary);std::vector<uint8_t>d{std::istreambuf_iterator<char>(f),{}};if(!m.loadState(d))return 1;
 m.scene=&sc;m.drawing=false;int n=atoi(v[2]);srand(atoi(v[3]));std::string out=v[4];int mode=atoi(v[5]);
 FILE*L=fopen((out+"/index.txt").c_str(),"w");std::ofstream R(out+"/data.bin",std::ios::binary);long pos=0;std::set<uint64_t> seen;int hold=0,act=0;bool life=!getenv("DIE");
 for(int i=0;i<n&&!m.halted;i++){if(life&&i%90==0)m.poke16(0x382CC,9+rand()%12);if(life&&m.peek16(0x382cc)<9)m.poke16(0x382cc,9);
  if(--hold<=0){int r=rand()%100;int dir=mode==1?8:mode==2?4:(rand()%2?8:4);if(r<40){act=dir;hold=30+rand()%60;}else if(r<50){act=1|dir;hold=20;}else if(r<58){act=2;hold=25;}else if(r<66){act=2|16;hold=6;}else if(r<83){act=16;hold=5+rand()%10;}else if(r<93){act=1|dir|16;hold=20;}else{act=mode==1?4:mode==2?8:0;hold=15;}}
  if(mode==5&&hold<=1){act=rand()%3?2:1;hold=60+rand()%90;}if(mode==6)act=0;m.joy=act;sc.blits.clear();m.runFrame();m.sound.clear();
  // sprites: channels or attached pairs, joined when side by side
  for(int y=0;y<313;y++){auto&l=sc.line[y];struct U{int x,h,ch;bool at;};std::vector<U> u;
   for(int s=0;s<8;s+=2){auto&p=l.sprite[s],&q=l.sprite[s+1];auto same=[&](int v,int c){auto&a=sc.line[v].sprite[c];auto&b=sc.line[v-1].sprite[c];return a.on&&b.on&&a.x==b.x;};auto bg=[&](int c){if(!y||!l.on||!l.sprite[c].on||same(y,c))return 0;int h=1;while(y+h<244&&same(y+h,c))h++;return h;};int po=bg(s),qo=bg(s+1);
     if(po&&qo&&q.attached&&p.x==q.x&&po==qo)u.push_back({p.x,po,s,true});
     else{if(po)u.push_back({p.x,po,s,false});if(qo)u.push_back({q.x,qo,s+1,false});}}
   std::sort(u.begin(),u.end(),[](const U&a,const U&b){return a.x<b.x;});
   for(size_t i0=0;i0<u.size();){size_t i1=i0+1;while(i1<u.size()&&u[i1].x==u[i1-1].x+16&&u[i1].h==u[i0].h&&u[i1].at==u[i0].at)i1++;
     int cols=i1-i0,h=u[i0].h,w=cols*16;std::vector<uint8_t> im(w*h*4);std::string keys;uint64_t g=hashStart();bool any=false;int um=0;
     for(int k=0;k<cols;k++){auto&q=u[i0+k];uint64_t e=hs(y,q.ch,h,hashStart());if(q.at)e=hs(y,q.ch+1,h,e);keys+=k?"":" ";for(int r=0;r<h;r++){auto&A=sc.line[y+r].sprite[q.ch].data;auto&B=sc.line[y+r].sprite[q.ch|1].data;char b[24];snprintf(b,24,q.at?"%04x%04x%04x%04x":"%04x%04x",A[0],A[1],B[0],B[1]);keys+=b;}if(k+1<cols)keys+=" ";g=g*31+e;
      for(int r=0;r<h&&y+r<313;r++){auto&ll=sc.line[y+r];auto&da=ll.sprite[q.ch].data;auto&db=ll.sprite[q.ch|1].data;uint32_t A=da[0]<<16|da[1],B=q.at?db[0]<<16|db[1]:0;for(int x=0;x<16;x++){int z=(A>>(31-x)&1)|(A>>(15-x)&1)<<1|(B>>(31-x)&1)<<2|(B>>(15-x)&1)<<3;if(!z)continue;any=true;um|=1<<z;
        int ci=q.at?16+z:16+(q.ch/2)*4+z;int co=ll.color[ci];uint8_t*p=&im[(r*w+k*16+x)*4];p[0]=(co>>8&15)*17;p[1]=(co>>4&15)*17;p[2]=(co&15)*17;p[3]=255;}}}
     for(uint8_t b:im)g=g*1099511628211ull^b;
     std::string rs;{int b0=u[i0].at?17:17+(u[i0].ch/2)*4,n0=u[i0].at?15:3;for(int q=0;q<15;q++){char t[8];snprintf(t,8,q?",%03X":"%03X",q<n0?l.color[b0+q]:0);rs+=t;}}
     if(any&&y<244&&y>3&&seen.insert(g).second){fprintf(L,"S %u %d %d %d %d %d %d %ld %s %x%s\n",m.frame,y,u[i0].x,u[i0].ch,u[i0].at,w,h,pos,rs.c_str(),um,keys.c_str());R.write((char*)im.data(),im.size());pos+=im.size();}
     i0=i1;}}
  if(sc.line[144].on&&(sc.line[144].con0>>8)==0x66&&m.peek32(0x382be)<0x46300){uint32_t mp=m.peek32(0x382be);for(int c=-2;c<12;c++){uint64_t g=77;bool any=false;for(int k=0;k<21;k++){int t=m.ram[mp+c*7-7+k];g=hashAdd(g,t);if(k>6&&k<14&&t)any=true;}for(int q=1;q<8;q++)g=hashAdd(g,sc.line[144].color[q]);if(any&&seen.insert(g).second){fprintf(L,"T %u",m.frame);for(int k=0;k<21;k++)fprintf(L," %d",m.ram[mp+c*7-7+k]);for(int q=1;q<8;q++)fprintf(L," %03X",sc.line[144].color[q]);fprintf(L,"\n");}}}
  // blitted objects, three planes at a time
  for(size_t k=0;k+2<sc.blits.size();k++){auto&a=sc.blits[k],&b=sc.blits[k+1],&e=sc.blits[k+2];int st=a.words*2+a.amod;uint32_t P=b.a-a.a;
   if(a.words==2&&a.lines==25&&a.amod==0)continue;k+=0;if(a.a==0x37cfc||st<=0||b.d-a.d!=0x41a0||e.d-b.d!=0x41a0||e.a-b.a!=P||P%st||P>20000||P==0)continue;
   uint32_t o=a.d-(a.d>=0x67fa0?0x67fa0:0x5bac0);int row=o/84;int y=44+row;if(y>240)continue;auto&l=sc.line[y+a.lines/2>243?243:y+a.lines/2];if(!l.on)continue;
   uint64_t g=a.a*31ull+st*7919+a.lines*977+a.words;for(int q=1;q<8;q++)g=hashAdd(g,l.color[q]);if(!seen.insert(g).second)continue;
   fprintf(L,"B %u %05X %d %u %d %d %d %d",m.frame,a.a,st,P,a.words,a.lines,a.con0>>12,row);for(int q=1;q<8;q++)fprintf(L," %03X",l.color[q]);
   if(a.a>=P){} fprintf(L,"\n");}
 }
 std::ofstream(out+"/ram.bin",std::ios::binary).write((char*)m.ram,m.CHIP);
 printf("%s uniq %zu f%u life %d halt %s\n",out.c_str(),seen.size(),m.frame,m.peek16(0x382cc),m.message.c_str());fclose(L);}
