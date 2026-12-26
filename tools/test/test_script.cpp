#include "../../DayPulse/parse.h"
#include <stdio.h>
#include <string>
int main(){
  std::string pre = "<html><head><script>window.dataLayer=[];for(var i=0;i<3;i++){x(i)}</script>"
    "<!-- old <table><tr><td>x</td></tr></table> --><style>a>b{color:red}</style>"
    "<script type='text/javascript'>if(a<b&&c>d){}var s='</div>';</script></head><body>";
  std::string tbl = "<table><thead><tr><th>Holiday</th><th>2026</th><th>2027</th></tr></thead><tbody>"
    "<tr><th scope='row'>Labour Day<sup><a href='#fn5'>5</a></sup></th><td>Monday 4 May</td><td>Monday 3 May</td></tr>"
    "<tr><th scope='row'>King's Birthday</th><td><p>Monday 5 October</p></td><td>Monday 4 October</td></tr>"
    "<tr><th scope='row'>Christmas Day</th><td>Friday 25 December</td><td>Saturday 25 December and Monday 27 December</td></tr>"
    "<tr><th scope='row'>Boxing Day</th><td>Saturday 26 December and Monday 28 December</td><td>Sunday 26 December</td></tr></tbody></table>";
  std::string terms = "<script>for(j=0;j<2;j++){}</script><h2>2027</h2><ul><li><strong>Term 1</strong>: Wednesday 27 January to Thursday 25 March (9 weeks)</li>"
    "<li>Term 2: Monday 12 April to Friday 25 June (11 weeks)</li></ul>";
  static Data d; HolidayReader hr(&d); std::string h=pre+tbl; hr.feed(h.data(),h.size()); hr.finish();
  static Data t; TermReader tr(&t,2026); std::string h2=pre+terms; tr.feed(h2.data(),h2.size()); tr.finish();
  printf("holiday rows %d (want 4), holidays %d (want 10), terms %d (want 2)\n",hr.rows,d.nHol,tr.found);
  return (hr.rows==4&&d.nHol==10&&tr.found==2)?0:1;
}
