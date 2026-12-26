// Renders DayPulse screens to PPM files for checking layouts on a PC, and checks every joke fits.
#include "../../DayPulse/ui.h"
#include "../../DayPulse/quips.h"
#include "../../DayPulse/fonts.h"
#include <stdio.h>
#include <string.h>
#include <vector>
static void save(Gfx&g,const char*n){ FILE*f=fopen(n,"wb"); fprintf(f,"P6 %d %d 255\n",g.W,g.H);
  for(int i=0;i<g.W*g.H;i++){uint16_t c=g.buf[i]; unsigned char p[3]={(unsigned char)((c>>11)<<3),(unsigned char)(((c>>5)&63)<<2),(unsigned char)((c&31)<<3)}; fwrite(p,1,3,f);} fclose(f);}
int main(){
  std::vector<uint16_t> tb(480*272); Gfx t; t.attach(tb.data(),480,272); int bad=0;
  for(int st=1;st<=2;st++) for(int k=0;k<Q_COUNT;k++) for(int i=0;i<quipCount(k,st);i++){
    const char*q=quipGet(k,st,i); int w; int lim;
    bool title=(k==Q_NIGHT_TITLE||k==Q_OUT_TITLE||k==Q_IN_TITLE||k==Q_TIMER_T);
    bool toast=(k>=Q_TOAST_OUT&&k<=Q_TOAST_NOTYET);
    if(title){ w=t.textW(C44,q); if(w>232) w=t.textW(C30,q); lim=232; }
    else if(toast){ w=t.textW(F18,q)+36; lim=264; }
    else if(k==Q_OUT_SUB){ w=t.textW(F14,q); lim=232; }
    else { w=t.textW(F18,q); if(w>236) w=t.textW(F14,q); lim=236; }
    if(w>lim){ printf("TOO WIDE (%d>%d) style %d kind %d: %s\n",w,lim,st,k,q); bad++; }
  }
  printf("quip fit check: %d too wide\n",bad);
  static Data d; Settings s; d.loadBuiltIn(); addBuiltInShow(d,"Gold Coast");
  d.binSync=1763366400; d.holSync=1763366400;
  UiStatus st; st.wifi=true; st.timeOk=true; st.rssi=-61; strcpy(st.ssid,"JBWiFi2.0"); strcpy(st.ip,"192.168.50.103");
  std::vector<uint16_t> buf(480*272);
  for(int rot=0;rot<2;rot++){
    Gfx g; if(rot) g.attach(buf.data(),272,480); else g.attach(buf.data(),480,272);
    const char*o=rot?"p":"l"; char fn[64];
    struct Sc{const char*n;Now now;int page;int tmode;uint32_t ms;} sc[]={
      {"a_clock",{dayNum(2026,12,26),18*60+32,41},PG_CLOCK,0,5000},
      {"b_clock_binnight",{dayNum(2026,12,30),19*60+5,12},PG_CLOCK,1,5000},
      {"c_timer_running",{dayNum(2026,12,26),18*60+32,41},PG_TIMER,1,5000},
      {"d_cal_pills",{dayNum(2026,12,30),19*60+5,12},PG_CAL,1,5000},
      {"e_alarm",{dayNum(2026,12,26),18*60+37,0},PG_CLOCK,2,1000},
      {"f_settings",{dayNum(2026,12,26),18*60+32,0},PG_SET,0,5000},
    };
    for(auto&c:sc){ d.bin[0]={dayNum(2026,12,31),7}; d.bin[1]={dayNum(2026,12,31),14}; d.bin[2]={dayNum(2027,1,7),14};
      Ui ui; ui.page=c.page; ui.ms=c.ms; d.outDay=0; d.doneDay=0; s.style=1;
      if(c.tmode==1){ ui.tm.setSec=300; ui.tm.start(c.ms-28000); }
      if(c.tmode==2){ ui.tm.lastLen=300; ui.tm.ringing=true; ui.tm.ringSince=0; }
      ui.draw(g,d,s,c.now,st); snprintf(fn,64,"%s_%s.ppm",o,c.n); save(g,fn);}
  }
  return bad?1:0;
}
