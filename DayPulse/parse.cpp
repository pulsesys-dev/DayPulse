#include "parse.h"
#include <string.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

bool containsCI(const char *h, const char *n) {
  size_t ln = strlen(n);
  if (!ln) return true;
  for (; *h; h++) {
    size_t i = 0;
    while (i < ln && h[i] && tolower((unsigned char)h[i]) == tolower((unsigned char)n[i])) i++;
    if (i == ln) return true;
  }
  return false;
}

static void trim(char *s) {
  char *p = s; while (*p == ' ') p++;
  if (p != s) memmove(s, p, strlen(p) + 1);
  size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == ':')) s[--n] = 0;
}

// ---------------- scanner ----------------
static bool blockTag(const char *t) {
  static const char *b[] = {"p", "li", "h1", "h2", "h3", "h4", "h5", "h6", "div", "br", "dt", "dd", "ul", "ol",
                            "section", "article", "header", "footer", "table", "caption", "tr", 0};
  for (int i = 0; b[i]; i++) if (!strcmp(t, b[i])) return true;
  return false;
}

void HtmlScanner::feed(const char *p, size_t n) { for (size_t i = 0; i < n && !done; i++) ch(p[i]); }
void HtmlScanner::finish() { if (inCell) endCell(); if (nCells) endRow(); flushLine(); }

void HtmlScanner::emitText(char c) {
  if (skip) return;
  if (c == '\n' || c == '\r' || c == '\t') c = ' ';
  if (inTitle && titleLen < (int)sizeof(title) - 1 && (c != ' ' || titleLen)) title[titleLen++] = c;
  if (c == ' ') {
    if (lineLen && line[lineLen - 1] != ' ' && lineLen < HS_LINE_LEN - 1) line[lineLen++] = ' ';
    if (inCell && cellLen && cells[nCells][cellLen - 1] != ' ' && cellLen < HS_CELL_LEN - 1) cells[nCells][cellLen++] = ' ';
    return;
  }
  if (lineLen < HS_LINE_LEN - 1) line[lineLen++] = c;
  if (inCell && cellLen < HS_CELL_LEN - 1) cells[nCells][cellLen++] = c;
}

void HtmlScanner::flushLine() {
  line[lineLen] = 0;
  while (lineLen && line[lineLen - 1] == ' ') line[--lineLen] = 0;
  if (lineLen) {
    linesSeen++;
    if (!sample[0]) {  // remember the first line that looks like it holds a date ("27 January")
      int dd[1], mm[1], yy[1];
      if (findDayMonth(line, dd, mm, yy, 1)) snprintf(sample, sizeof sample, "%s", line[0] == ' ' ? line + 1 : line);
    }
    onLine(line[0] == ' ' ? line + 1 : line);
  }
  lineLen = 0;
}

void HtmlScanner::endCell() {
  if (!inCell) return;
  cells[nCells][cellLen] = 0;
  trim(cells[nCells]);
  inCell = false;
  if (nCells < HS_CELLS - 1) nCells++;
}

void HtmlScanner::endRow() {
  if (inCell) endCell();
  if (nCells) { rowsSeen++; onRow(cells, nCells); }
  nCells = 0;
}

void HtmlScanner::endTag() {
  tag[tagLen] = 0;
  bool close = tag[0] == '/';
  char *t = tag + (close ? 1 : 0);
  for (char *q = t; *q; q++) *q = (char)tolower((unsigned char)*q);
  if (skip) {
    if (close && !strcmp(t, skipTag)) skip = 0;
    return;
  }
  if (!close && (!strcmp(t, "script") || !strcmp(t, "style"))) {
    rawEnd = t[1] == 'c' ? "</script" : "</style"; rawPos = 0; return;
  }
  if (!close && !strcmp(t, "table")) { sawTable = true; tables++; }
  if (!strcmp(t, "title")) { inTitle = !close; if (close) title[titleLen] = 0; return; }
  if (!close && (!strcmp(t, "sup") || !strcmp(t, "noscript"))) {
    strncpy(skipTag, t, sizeof(skipTag) - 1); skipTag[sizeof(skipTag) - 1] = 0; skip = 1; return;
  }
  if (!strcmp(t, "td") || !strcmp(t, "th")) {
    if (close) endCell();
    else { if (inCell) endCell(); inCell = true; cellLen = 0; }
    emitText(' ');
    return;
  }
  if (!strcmp(t, "tr")) { endRow(); flushLine(); return; }
  if (close && !strcmp(t, "table")) { endRow(); flushLine(); onTableEnd(); return; }
  if (blockTag(t)) flushLine();
  else emitText(' ');
}

void HtmlScanner::ch(char c) {
  uint8_t b = (uint8_t)c;
  bytes++;
  if (rawEnd) {  // inside <script>/<style>: look only for the closing tag
    if (rawPos < (int)strlen(rawEnd)) {
      if (tolower((unsigned char)c) == rawEnd[rawPos]) rawPos++;
      else rawPos = (c == '<') ? 1 : 0;
    } else if (c == '>') { rawEnd = nullptr; rawPos = 0; }
    return;
  }
  if (comment) {  // inside <!-- -->
    if (c == '>' && comment >= 3) comment = 0;
    else comment = (c == '-') ? (comment < 3 ? comment + 1 : 3) : 1;
    return;
  }
  if (st == S_TAG) {
    if (tagLen == 3 && tagName && !memcmp(tag, "!--", 3)) { st = S_TEXT; comment = (c == '-') ? 2 : 1; return; }
    if (c == '>') { st = S_TEXT; endTag(); return; }
    if (tagName) {
      if (c == ' ' || c == '\n' || c == '\t' || (c == '/' && tagLen > 0)) tagName = false;
      else if (tagLen < (int)sizeof(tag) - 1) tag[tagLen++] = c;
    }
    return;
  }
  if (st == S_ENT) {
    if (c == ';' || entLen >= (int)sizeof(ent) - 1) {
      ent[entLen] = 0; st = S_TEXT;
      char out = 0;
      if (!strcmp(ent, "amp")) out = '&';
      else if (!strcmp(ent, "nbsp") || !strcmp(ent, "#160")) out = ' ';
      else if (!strcmp(ent, "ndash") || !strcmp(ent, "mdash") || !strcmp(ent, "#8211") || !strcmp(ent, "#8212")) out = '-';
      else if (!strcmp(ent, "rsquo") || !strcmp(ent, "lsquo") || !strcmp(ent, "#8217") || !strcmp(ent, "#39") || !strcmp(ent, "apos")) out = '\'';
      else if (!strcmp(ent, "quot")) out = '"';
      else if (!strcmp(ent, "lt")) out = '<';
      else if (!strcmp(ent, "gt")) out = '>';
      else out = ' ';
      emitText(out);
      return;
    }
    ent[entLen++] = c;
    return;
  }
  // text
  if (u8need) {
    u8[u8n++] = b;
    if (u8n < u8need) return;
    u8need = 0;
    if (u8n == 3 && u8[0] == 0xE2 && u8[1] == 0x80) {
      if (u8[2] == 0x99 || u8[2] == 0x98) emitText('\'');
      else if (u8[2] == 0x93 || u8[2] == 0x94) emitText('-');
      else emitText(' ');
    } else emitText(' ');
    return;
  }
  if (b >= 0x80) {
    if ((b & 0xE0) == 0xC0) u8need = 2; else if ((b & 0xF0) == 0xE0) u8need = 3; else if ((b & 0xF8) == 0xF0) u8need = 4; else return;
    u8[0] = b; u8n = 1; return;
  }
  if (c == '<') { st = S_TAG; tagLen = 0; tagName = true; return; }
  if (c == '&') { st = S_ENT; entLen = 0; return; }
  emitText(c);
}

// ---------------- date finding ----------------
// Finds "27 January", "Tuesday 27 January", "27 August 2027", "Thursday 21, Friday 22 and Monday 25 January".
int findDayMonth(const char *s, int *days, int *months, int *years, int max) {
  int n = 0;
  int pend[8]; int np = 0;  // days waiting for a month name
  const char *p = s;
  while (*p && n < max) {
    if (isdigit((unsigned char)*p)) {
      char *e; long v = strtol(p, &e, 10);
      int len = (int)(e - p);
      if (len == 4 && v >= 2000 && v < 2100) {  // a year: applies to the dates just found without one
        for (int i = n - 1; i >= 0 && years[i] == 0; i--) years[i] = (int)v;
        p = e; continue;
      }
      if (len <= 2 && v >= 1 && v <= 31) {
        const char *q = e;
        while (*q == ' ' || *q == ',') q++;
        // skip "st/nd/rd/th"
        int m = isalpha((unsigned char)*q) ? monthFromName(q) : 0;
        if (m) {
          for (int i = 0; i < np && n < max; i++) { days[n] = pend[i]; months[n] = m; years[n] = 0; n++; }
          np = 0;
          if (n < max) { days[n] = (int)v; months[n] = m; years[n] = 0; n++; }
          while (isalpha((unsigned char)*q)) q++;
          p = q; continue;
        }
        if (np < 8) pend[np++] = (int)v;
      } else np = 0;
      p = e; continue;
    }
    if (*p == '/' ) np = 0;
    p++;
  }
  return n;
}

// ---------------- public holidays ----------------
void HolidayReader::onRow(char cells[][HS_CELL_LEN], int n) {
  if (done || n < 2) return;
  int ny = 0;
  for (int i = 1; i < n; i++) { int y = atoi(cells[i]); if (y >= 2000 && y < 2100 && strlen(cells[i]) <= 6) ny++; }
  if (ny == n - 1) {  // header row
    for (int i = 0; i < n; i++) years[i] = i ? atoi(cells[i]) : 0;
    return;
  }
  if (!years[1]) return;
  char name[48];
  strncpy(name, cells[0], sizeof(name) - 1); name[sizeof(name) - 1] = 0;
  // drop footnote digits stuck to the end ("New Year's Day1")
  size_t L = strlen(name);
  while (L > 1 && isdigit((unsigned char)name[L - 1])) name[--L] = 0;
  trim(name);
  uint8_t flags = 0;
  if (containsCI(name, "Royal Queensland Show") || containsCI(name, "Ekka")) { strcpy(name, "Ekka (Brisbane only)"); flags = HF_EKKA; }
  else if (containsCI(name, "Christmas Eve")) { strcpy(name, "Christmas Eve (from 6pm)"); flags = HF_PART; }
  else { char *br = strchr(name, '('); if (br) { *br = 0; trim(name); } }
  if (!name[0]) return;
  for (int c = 1; c < n && c < HS_CELLS; c++) {
    if (!years[c]) continue;
    int dd[4], mm[4], yy[4];
    int k = findDayMonth(cells[c], dd, mm, yy, 4);
    for (int i = 0; i < k; i++) {
      char nm[64];
      if (i == 0) snprintf(nm, sizeof nm, "%s", name);
      else snprintf(nm, sizeof nm, "%s (extra day)", name);
      d->addHoliday(dayNum(years[c], mm[i], dd[i]), nm, (uint8_t)(flags | (i ? HF_EXTRA : 0)));
    }
  }
  rows++;
}

// ---------------- show holidays ----------------
void ShowReader::onRow(char cells[][HS_CELL_LEN], int n) {
  if (n >= 1 && containsCI(cells[0], "Date in")) {
    const char *p = cells[0]; while (*p && !isdigit((unsigned char)*p)) p++;
    year = atoi(p);
    return;
  }
  if (n < 2) return;
  bool match = false;
  for (int i = 1; i < n; i++) if (containsCI(cells[i], region)) match = true;
  if (!match) return;
  int dd[2], mm[2], yy[2];
  if (findDayMonth(cells[0], dd, mm, yy, 2) < 1) return;
  int y = yy[0] ? yy[0] : year;
  if (!y) return;
  char nm[40];
  const char *ev = n >= 3 && cells[2][0] ? cells[2] : "Show holiday";
  snprintf(nm, sizeof nm, "%s", ev);
  d->addHoliday(dayNum(y, mm[0], dd[0]), nm, HF_SHOW);
  found++;
}

// ---------------- school terms ----------------
void TermReader::onLine(const char *line) {
  const char *p = line;
  while (*p == ' ' || *p == '*') p++;
  if (!strncmp(p, "Term ", 5) && p[5] >= '1' && p[5] <= '4' && !isdigit((unsigned char)p[6])) {
    int n = p[5] - '0';
    int dd[4], mm[4], yy[4];
    int k = findDayMonth(p + 6, dd, mm, yy, 4);
    if (k < 2) return;
    int ys = yy[0] ? yy[0] : year, ye = yy[1] ? yy[1] : year;
    int32_t s = dayNum(ys, mm[0], dd[0]), e = dayNum(ye, mm[1], dd[1]);
    if (e - s < 28 || e - s > 120) return;  // professional-development day lines are short
    d->addTerm(ys, n, s, e);
    found++;
    return;
  }
  // a short line holding a year is a heading ("2027", "2026 term dates")
  if (strlen(p) < 60) {
    for (const char *q = p; *q; q++) {
      if (isdigit((unsigned char)q[0]) && (q == p || !isdigit((unsigned char)q[-1]))) {
        char *e; long v = strtol(q, &e, 10);
        if (e - q == 4 && v >= 2000 && v < 2100) { year = (int)v; return; }
      }
    }
  }
}
void TermReader::onRow(char cells[][HS_CELL_LEN], int n) {
  char buf[HS_LINE_LEN]; buf[0] = 0;
  for (int i = 0; i < n; i++) { strncat(buf, cells[i], sizeof(buf) - strlen(buf) - 2); strcat(buf, " "); }
  onLine(buf);
}

// ---------------- Gold Coast waste services ----------------
static int classify(const char *t) {
  if (containsCI(t, "recycl")) return BIN_RECYCLE;
  if (containsCI(t, "green") || containsCI(t, "garden")) return BIN_GREEN;
  if (containsCI(t, "general") || containsCI(t, "waste") || containsCI(t, "rubbish") || containsCI(t, "landfill")) return BIN_GENERAL;
  return -1;
}
static void stripTags(const char *s, size_t n, char *out, size_t on) {
  size_t o = 0; bool tg = false;
  for (size_t i = 0; i < n && o + 1 < on; i++) {
    if (s[i] == '<') tg = true; else if (s[i] == '>') tg = false; else if (!tg) out[o++] = s[i];
  }
  out[o] = 0;
}
static bool findDMY(const char *s, int &d, int &m, int &y) {
  for (const char *p = s; *p; p++) {
    if (!isdigit((unsigned char)*p) || (p > s && isdigit((unsigned char)p[-1]))) continue;
    int a, b, c;
    if (sscanf(p, "%d/%d/%d", &a, &b, &c) == 3 && a >= 1 && a <= 31 && b >= 1 && b <= 12) {
      d = a; m = b; y = c < 100 ? 2000 + c : c; return true;
    }
  }
  int dd[1], mm[1], yy[1];
  if (findDayMonth(s, dd, mm, yy, 1) == 1 && yy[0]) { d = dd[0]; m = mm[0]; y = yy[0]; return true; }
  return false;
}

// Each service is an <article> (or .waste-services-result) with an <h3> naming the bin and a
// ".next-service" element like "Tue 10/11/2026".
int parseWasteHtml(const char *html, int32_t out[BIN_COUNT]) {
  const char *marker = strstr(html, "<article") ? "<article" : "waste-services-result";
  int found = 0;
  const char *st = strstr(html, marker);
  while (st) {
    const char *nx = strstr(st + 1, marker);
    const char *en = nx ? nx : st + strlen(st);
    const char *h = strstr(st, "<h3");
    if (h && h < en) {
      const char *hg = strchr(h, '>'), *he = hg ? strstr(hg, "</h3>") : nullptr;
      if (hg && he && he < en) {
        char t[96]; stripTags(hg + 1, (size_t)(he - hg - 1), t, sizeof t);
        int type = classify(t);
        const char *ns = strstr(st, "next-service");
        if (type >= 0 && ns && ns < en) {
          const char *ng = strchr(ns, '>');
          if (ng && ng < en) {
            const char *ne = strstr(ng, "</div>");
            if (!ne || ne > en) ne = en;
            char txt[96]; stripTags(ng + 1, (size_t)(ne - ng - 1), txt, sizeof txt);
            int d, m, y;
            if (findDMY(txt, d, m, y)) { out[type] = dayNum(y, m, d); found++; }
          }
        }
      }
    }
    st = nx;
  }
  return found;
}
