#include "../../DayPulse/model.h"
#include "../../DayPulse/parse.h"
#include <stdio.h>
#include <string.h>
#include <string>
static int fails=0;
#define CHECK(c,m) do{ if(c) printf("  ok   %s\n",m); else {printf("  FAIL %s\n",m); fails++;} }while(0)
static void feedAll(HtmlScanner&s,const std::string&h){ for(size_t i=0;i<h.size();i+=37) s.feed(h.data()+i, std::min<size_t>(37,h.size()-i)); s.finish(); }
static int32_t D(int y,int m,int d){return dayNum(y,m,d);}
int main(){
  printf("dates\n");
  int y,m,d; ymd(D(2026,11,17),y,m,d); CHECK(y==2026&&m==11&&d==17,"roundtrip");
  CHECK(weekday(D(2026,11,17))==2,"17 Nov 2026 is Tuesday");
  printf("holiday table\n");
  std::string h = "<html><body><h1>Public holidays</h1><table><thead><tr><th>Holiday</th><th>2026</th><th>2027</th><th>2028</th><th>2029</th></tr></thead><tbody>"
   "<tr><td>New Year&rsquo;s Day<sup>1</sup></td><td>Thursday 1 January</td><td>Friday 1 January</td><td>Saturday 1 January and Monday 3 January</td><td>Monday 1 January</td></tr>"
   "<tr><td>Royal Queensland Show (Brisbane area only)<sup>6</sup></td><td>Wednesday 12 August</td><td>Wednesday 11 August</td><td>Wednesday 16 August</td><td>Wednesday 15 August</td></tr>"
   "<tr><td>King\xE2\x80\x99s Birthday<sup>5</sup></td><td>Monday&nbsp;5 October</td><td>Monday 4 October</td><td>Monday 2 October</td><td>Monday 1 October</td></tr>"
   "<tr><td>Christmas Eve<sup>7</sup> (24 December) 6pm to midnight</td><td>Thursday 24 December</td><td>Friday 24 December</td><td>Sunday 24 December</td><td>Monday 24 December</td></tr>"
   "<tr><td>Boxing Day<sup>1</sup></td><td>Saturday 26 December and Monday 28 December</td><td>Sunday 26 December and Tuesday 28 December</td><td>Tuesday 26 December</td><td>Wednesday 26 December</td></tr>"
   "</tbody></table><h2>Previous years</h2><ul><li>2025</li></ul><table><tr><td>x</td><td>2020</td></tr></table></body></html>";
  static Data dt; HolidayReader hr(&dt); feedAll(hr,h); dt.sortHolidays();
  CHECK(hr.rows==5,"5 rows");
  CHECK(dt.nHol==23,"23 holidays (5x4 + 3 extra days)");
  Settings s;
  const Holiday*x=holidayOn(dt,s,D(2028,1,3)); CHECK(x&&!strcmp(x->name,"New Year's Day (extra day)"),"2028 extra NYD");
  x=holidayOn(dt,s,D(2026,10,5)); CHECK(x&&!strcmp(x->name,"King's Birthday"),"King's Birthday apostrophe + nbsp");
  CHECK(!holidayOn(dt,s,D(2026,8,12)),"Ekka hidden by default");
  x=holidayOn(dt,s,D(2026,12,24)); CHECK(x&&(x->flags&HF_PART),"Christmas Eve part day");
  x=holidayOn(dt,s,D(2026,12,28)); CHECK(x&&!strcmp(x->name,"Boxing Day (extra day)"),"Boxing Day extra");
  printf("show holidays\n");
  std::string sh="<h2 id='dates2027'>2027</h2><table><tr><th>Date in 2027</th><th>District</th><th>Event</th></tr>"
   "<tr><td>27 August 2027</td><td>City of Gold Coast</td><td>Gold Coast Show</td></tr><tr><td>Friday 3 September</td><td>Redland City</td><td>Redland Show</td></tr></table>"
   "<table><tr><th>Date in 2026</th><th>District</th><th>Event</th></tr><tr><td>Friday 28 August</td><td>City of Gold Coast</td><td>Gold Coast Show</td></tr></table>";
  static Data ds; ShowReader sr(&ds,"Gold Coast"); feedAll(sr,sh); ds.sortHolidays();
  CHECK(sr.found==2 && ds.hol[0].day==D(2026,8,28) && ds.hol[1].day==D(2027,8,27),"Gold Coast show 2026+2027");
  printf("terms\n");
  std::string tp="<h1>Term dates</h1><h2>2026 term dates</h2><ul><li><strong>Term 1</strong>: Tuesday 27 January to Thursday 2 April&mdash;10 weeks</li>"
   "<li><strong>Term 2:</strong> Monday 20 April to Friday 26 June\xE2\x80\x94""10 weeks</li></ul><h3>Staff professional development days</h3><ul><li><strong>Term 1:</strong> Thursday 22 January to Friday 23 January&mdash;2 days</li>"
   "<li>Term 3: Friday 4 September&mdash;1 day</li></ul>"
   "<h2>2027</h2><p><strong>Term 1</strong>: Wednesday 27 January to Thursday 25 March (9 weeks)</p><p>Term 4: Tuesday 5 October to Friday 10 December</p>"
   "<p>Staff professional development days: Thursday 21, Friday 22 and Monday 25 January (Term 1)</p><p>Last updated 3 March 2026</p>";
  static Data dterm; TermReader tr(&dterm,2026); feedAll(tr,tp); dterm.sortTerms();
  CHECK(tr.found==4,"4 terms found, PD lines ignored");
  CHECK(dterm.term[0].start==D(2026,1,27)&&dterm.term[0].end==D(2026,4,2),"2026 T1");
  CHECK(dterm.term[2].year==2027&&dterm.term[2].end==D(2027,3,25),"2027 T1");
  int dd[4],mm[4],yy[4]; int k=findDayMonth("Thursday 21, Friday 22 and Monday 25 January",dd,mm,yy,4); CHECK(k==3&&dd[0]==21&&mm[2]==1,"list of days");
  printf("waste html\n");
  const char* wh="<div class='waste-services-results'><article><h3>General waste</h3><div class=\"next-service\">Tue 17/11/2026</div></article>"
   "<article><h3>Recycling</h3><div class=\"next-service\"> Tue 24/11/2026 </div></article><article><h3>Green Organics</h3><div class='next-service'>Tue 17/11/2026</div></article></div>";
  int32_t o[3]={0,0,0}; CHECK(parseWasteHtml(wh,o)==3&&o[0]==D(2026,11,17)&&o[1]==D(2026,11,24)&&o[2]==D(2026,11,17),"3 services");
  printf("bin state machine\n");
  static Data b; Settings bs; b.bin[0]={D(2026,11,19),7}; b.bin[1]={D(2026,11,19),14}; b.bin[2]={D(2026,11,26),14};
  Now n{D(2026,11,17),18*60+2,0}; BinView v=binView(b,bs,n);
  CHECK(v.st==BS_COUNTDOWN&&v.day==D(2026,11,19)&&v.mask==3,"Tue: countdown to Thu general+recycling");
  CHECK(v.secsLeft==(24*60-2)*60L,"23h58m to Wed 6pm");
  CHECK(!binTap(b,bs,n),"tap 2 days out ignored");
  n={D(2026,11,18),18*60,0}; v=binView(b,bs,n); CHECK(v.st==BS_NIGHT,"Wed 6pm bin night");
  CHECK(binTap(b,bs,n)&&binView(b,bs,n).st==BS_OUT,"tap -> out");
  CHECK(binUndo(b,bs,n)&&binView(b,bs,n).st==BS_NIGHT,"hold -> undo");
  binTap(b,bs,n);
  b.bin[0].next=D(2026,11,26); b.bin[1].next=D(2026,12,3);  // council already rolled
  n={D(2026,11,19),9*60,0}; v=binView(b,bs,n); CHECK(v.st==BS_OUT&&v.day==D(2026,11,19),"council rolled mid-cycle keeps today");
  n={D(2026,11,19),12*60,0}; v=binView(b,bs,n); CHECK(v.st==BS_BRINGIN,"noon bring in");
  CHECK(binTap(b,bs,n),"tap in"); v=binView(b,bs,n); CHECK(v.st==BS_COUNTDOWN&&v.day==D(2026,11,26)&&v.mask==5,"next Thu general+green");
  n={D(2026,12,20),10*60,0}; v=binView(b,bs,n); CHECK(v.st==BS_COUNTDOWN&&v.day==D(2026,12,24),"offline weeks: rolls forward");
  printf("school\n");
  static Data sd; sd.loadBuiltIn();
  SchoolView sv=schoolView(sd,D(2026,11,17)); CHECK(sv.inTerm&&sv.term==4&&sv.week==7&&sv.weeks==10,"17 Nov: Term 4 week 7 of 10");
  sv=schoolView(sd,D(2026,12,20)); CHECK(!sv.inTerm&&sv.nextStart==D(2027,1,27)&&sv.holStart==D(2026,12,12),"Dec: holidays, back 27 Jan");
  CHECK(isSchoolHoliday(sd,D(2026,12,20))&&!isSchoolHoliday(sd,D(2026,11,17)),"school holiday test");
  Event ev[10]; Settings us; static Data ud; ud.loadBuiltIn(); addBuiltInShow(ud,"Gold Coast"); ud.bin[0]={D(2026,11,19),7};ud.bin[1]={D(2026,11,19),14};ud.bin[2]={D(2026,11,26),14};
  int ne=upcoming(ud,us,Now{D(2026,11,17),600,0},ev,10); CHECK(ne==10&&ev[0].kind==EV_BIN,"upcoming list");
  for(int i=0;i<ne;i++){char b2[24];fmtDay(ev[i].day,b2,24);printf("     %s  k%d m%d %s\n",b2,ev[i].kind,ev[i].mask,ev[i].text);}
  printf(fails?"\n%d FAILED\n":"\nall passed\n",fails); return fails?1:0;
}
