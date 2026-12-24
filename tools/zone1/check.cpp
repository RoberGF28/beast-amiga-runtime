// chk PACK STATE frames seed mode [every outprefix] : plays, draws, and at scale 1 compares with the emulator
#include "remaster.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <map>
#include <string>
#include <fstream>
#include <iterator>
static Amiga m; static Scene sc; static Remaster R;
static std::vector<uint8_t> rd(const char*p){std::ifstream f(p,std::ios::binary);return{std::istreambuf_iterator<char>(f),{}};}
int main(int c,char**v){auto t0=std::chrono::steady_clock::now();if(!R.load(rd(v[1]))){puts("pack");return 1;}double tl=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
 if(!m.loadState(rd(v[2])))return 1;m.scene=&sc;int n=atoi(v[3]);srand(atoi(v[4]));int mode=atoi(v[5]),every=c>6?atoi(v[6]):0;
 int hold=0,act=0,drawn=0,no=0,badf=0,unk=0,sh=0;long bad=0;double td=0;
 for(int i=0;i<n&&!m.halted;i++){if(m.peek16(0x382cc)<9)m.poke16(0x382cc,12);
  if(--hold<=0){int r=rand()%100;int dir=mode==1?8:mode==2?4:(rand()%2?8:4);if(r<40){act=dir;hold=30+rand()%60;}else if(r<50){act=1|dir;hold=20;}else if(r<58){act=2;hold=25;}else if(r<66){act=2|16;hold=6;}else if(r<83){act=16;hold=5+rand()%10;}else if(r<93){act=1|dir|16;hold=20;}else{act=mode==1?4:mode==2?8:0;hold=15;}}
  m.joy=act;m.runFrame();m.sound.clear();R.follow(sc);
  auto a=std::chrono::steady_clock::now();bool ok=R.draw(m,sc);td+=std::chrono::duration<double>(std::chrono::steady_clock::now()-a).count();
  if(!ok){no++;continue;}drawn++;if(R.unknown){if(unk++<6)printf("  f%d unknown %d\n",i,R.unknown);}
  if(R.width()==288&&i>3){int b=0,x0=999,x1=0,y0=999,y1=0;for(int y=0;y<200;y++)for(int x=0;x<288;x++)if(((R.out[y*288+x]^m.fb[(44+y)*Amiga::W+(144+x)*2])&0xffffff)){b++;x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y);}
    if(b){if(badf++<(getenv("ALL")?9999:12))printf("  f%d wrong %d box x%d..%d y%d..%d\n",i,b,x0,x1,y0,y1);bad+=b;static std::map<int,int> kind;int kk=(x0/24)*1000000+(x1/24)*10000+(y0/12)*100+y1/12;if(c>7&&!kind[kk]++&&kind.size()<9){FILE*f=fopen((std::string(v[7])+"_"+std::to_string(kind.size())).c_str(),"wb");fwrite(R.out.data(),4,R.out.size(),f);for(int y=0;y<200;y++)fwrite(&m.fb[(44+y)*Amiga::W+288],4,576,f);fclose(f);}}}
  else if(every&&i%every==0&&R.width()>288){char p[200];snprintf(p,200,"%s%02d.raw",v[7],sh++);FILE*f=fopen(p,"wb");fwrite(R.out.data(),4,R.out.size(),f);fclose(f);}
 }
 printf("%s seed %s: load %.2fs drawn %d other-screen %d wrong frames %d (%ld px) unknown-graphic frames %d draw %.2f ms\n",v[2],v[4],tl,drawn,no,badf,bad,unk,td/std::max(1,drawn+no)*1000);}
