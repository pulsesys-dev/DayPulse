// DayPulse - streaming HTML readers for the council, holiday and school-term pages.
// Portable so they can be tested on a PC.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "model.h"

#define HS_CELLS 8
#define HS_CELL_LEN 160
#define HS_LINE_LEN 320

// Turns HTML into table rows (cells) and text lines, fed a chunk at a time.
class HtmlScanner {
public:
  virtual ~HtmlScanner() {}
  void feed(const char *p, size_t n);
  void finish();
  bool done = false;  // set by a reader that has everything it needs

protected:
  virtual void onRow(char cells[][HS_CELL_LEN], int n) {}
  virtual void onLine(const char *line) {}
  virtual void onTableEnd() {}

private:
  enum { S_TEXT, S_TAG, S_ENT } st = S_TEXT;
  char tag[24]; int tagLen = 0; bool tagName = true;
  char ent[12]; int entLen = 0;
  int skip = 0;          // inside <sup> (tags still parsed)
  char skipTag[8] = "";
  // raw text: <script>/<style> contents are skipped by matching "</script" directly,
  // because scripts contain '<' and '>' (e.g. "i<n") that aren't tags
  const char *rawEnd = nullptr; int rawPos = 0;
  int comment = 0;       // inside <!-- -->: counts trailing '-' characters
  long bytes = 0;
public:
  long received() const { return bytes; }
  bool sawTable = false;
  int tables = 0, rowsSeen = 0, linesSeen = 0;
  char title[80] = "";
  char sample[96] = "";  // first line mentioning a month, for diagnostics
private:
  bool inTitle = false; int titleLen = 0;
  uint8_t u8[4]; int u8n = 0, u8need = 0;
  char cells[HS_CELLS][HS_CELL_LEN]; int nCells = 0; bool inCell = false; int cellLen = 0;
  char line[HS_LINE_LEN]; int lineLen = 0;
  void ch(char c);
  void emitText(char c);
  void endTag();
  void flushLine();
  void endCell();
  void endRow();
};

// qld.gov.au/recreation/travel/holidays/public  (first table: Holiday | 2026 | 2027 ...)
class HolidayReader : public HtmlScanner {
public:
  Data *d; int years[HS_CELLS] = {0}; int rows = 0;
  explicit HolidayReader(Data *dd) : d(dd) {}
protected:
  void onRow(char cells[][HS_CELL_LEN], int n) override;
  void onTableEnd() override { if (rows) done = true; }
};

// qld.gov.au/recreation/travel/holidays/show  (Date | District | Event, one table per year)
class ShowReader : public HtmlScanner {
public:
  Data *d; const char *region; int year = 0; int found = 0;
  ShowReader(Data *dd, const char *r) : d(dd), region(r) {}
protected:
  void onRow(char cells[][HS_CELL_LEN], int n) override;
};

// education.qld.gov.au term-dates and future-dates pages ("Term 1: Tuesday 27 January to Thursday 2 April")
class TermReader : public HtmlScanner {
public:
  Data *d; int year; int found = 0;
  TermReader(Data *dd, int curYear) : d(dd), year(curYear) {}
protected:
  void onLine(const char *line) override;
  void onRow(char cells[][HS_CELL_LEN], int n) override;
};

// Gold Coast "wasteservices" HTML (inside the JSON responseContent). Fills next dates; returns count.
int parseWasteHtml(const char *html, int32_t out[BIN_COUNT]);

// helpers (exposed for tests)
int findDayMonth(const char *s, int *days, int *months, int *years, int max);  // years[i]=0 when absent
bool containsCI(const char *hay, const char *needle);
