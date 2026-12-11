#pragma once
// RepoView: GitHub browser for PS4. Platform-independent: input in, requests out, pixels drawn.
#include <string>
#include <vector>
#include <deque>
#include <cstdio>
#include <cmath>
#include "gfx.h"
#include "json.h"

enum Btn : uint32_t { B_UP = 1, B_DOWN = 2, B_LEFT = 4, B_RIGHT = 8, B_CROSS = 16, B_CIRCLE = 32, B_TRI = 64, B_SQUARE = 128, B_L1 = 256, B_R1 = 512, B_OPTIONS = 1024, B_L2 = 2048, B_R2 = 4096 };

struct Req { int id; std::string url; bool raw; };
struct Resp { int id; int status; std::string body; std::string err; };

#define VERSION_STR "1.0"

// ---------- small helpers ----------
static std::string urlEnc(const std::string& s, bool keepSlash = false) {
  static const char* hx = "0123456789ABCDEF"; std::string o;
  for (unsigned char c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || (keepSlash && c == '/')) o += (char)c;
    else { o += '%'; o += hx[c >> 4]; o += hx[c & 15]; }
  }
  return o;
}
static std::string kfmt(long long n) {
  char b[32];
  if (n >= 1000000) snprintf(b, sizeof b, "%.1fm", n / 1e6);
  else if (n >= 10000) snprintf(b, sizeof b, "%lldk", n / 1000);
  else if (n >= 1000) snprintf(b, sizeof b, "%.1fk", n / 1e3);
  else snprintf(b, sizeof b, "%lld", n);
  return b;
}
static std::string sizefmt(long long n) { char b[32]; if (n >= 1 << 20) snprintf(b, sizeof b, "%.1f MB", n / 1048576.0); else if (n >= 1024) snprintf(b, sizeof b, "%.1f KB", n / 1024.0); else snprintf(b, sizeof b, "%lld B", n); return b; }
static std::string trimS(const std::string& s) { size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n"); return a == std::string::npos ? "" : s.substr(a, b - a + 1); }
static uint32_t langColor(const std::string& l) {
  struct LC { const char* n; uint32_t c; };
  static const LC T[] = { {"C++", RGB(243, 75, 125)}, {"C", RGB(85, 85, 85)}, {"JavaScript", RGB(241, 224, 90)}, {"TypeScript", RGB(49, 120, 198)}, {"Python", RGB(53, 114, 165)},
    {"Java", RGB(176, 114, 25)}, {"Kotlin", RGB(169, 123, 255)}, {"Swift", RGB(240, 81, 56)}, {"Go", RGB(0, 173, 216)}, {"Rust", RGB(222, 165, 132)}, {"C#", RGB(23, 134, 0)},
    {"GDScript", RGB(53, 85, 112)}, {"HTML", RGB(227, 76, 38)}, {"CSS", RGB(86, 61, 124)}, {"Shell", RGB(137, 224, 81)}, {"PHP", RGB(79, 93, 149)}, {"Ruby", RGB(112, 21, 22)}, {"Lua", RGB(0, 0, 128)}, {"Dart", RGB(0, 180, 171)} };
  for (auto& e : T) if (l == e.n) return e.c;
  uint32_t h = 2166136261u; for (char c : l) h = (h ^ (unsigned char)c) * 16777619u;
  return RGB(80 + h % 150, 80 + (h >> 8) % 150, 80 + (h >> 16) % 150);
}

// ---------- screens ----------
enum Kind { S_HOME, S_LIST, S_DIR, S_FILE };
enum Icon { I_NONE, I_REPO, I_DIR, I_FILE, I_USER, I_SEARCH, I_STAR, I_EDIT, I_BOOK, I_CLOCK, I_LINK };
struct Item { std::string title, sub, right, key, lang; int icon = I_NONE; long long size = -1; };
enum LStyle { L_TEXT, L_H1, L_H2, L_H3, L_CODE, L_BULLET, L_RULE, L_QUOTE };
struct Line { int style; std::string s; int no; bool first; };

struct Screen {
  int uid = 0; Kind k = S_HOME; std::string title, crumb;
  std::vector<Item> items; int sel = 0, top = 0;
  int pending = 0; std::string err;
  std::string repo, path;         // S_DIR / S_FILE
  std::string info1, info2, info3; // repo header
  std::vector<Line> lines; int scroll = 0; bool md = false; std::string fileMeta;
  struct Again { std::string url; int purpose; bool raw; }; std::vector<Again> reqs; // for retry
};

struct App {
  static const int W = 1920, H = 1080, MX = 110, TOP = 210, BOT = 965;
  Canvas cv; bool dirty = true; float t = 0;
  std::vector<Screen> st; int uidSeq = 1, reqSeq = 1;
  std::deque<Req> out; struct Pend { int id, uid, purpose; }; std::vector<Pend> pend;
  std::string query = "torvalds", dataDir, token, toast; float toastT = 0;
  std::vector<std::string> history;
  // keyboard
  bool kb = false, kbShift = false; int kr = 1, kc = 0;
  // input repeat
  uint32_t prevHeld = 0; float repT[16] = {0};

  void init(const std::string& dir) {
    cv.init(W, H); dataDir = dir; loadState();
    Screen h; h.k = S_HOME; h.uid = uidSeq++; h.title = "الرئيسية"; st.push_back(h); buildHome();
  }
  // ---------- persistence ----------
  std::string readFile(const std::string& p) { std::string s; FILE* f = fopen(p.c_str(), "rb"); if (!f) return s; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f); return s; }
  void loadState() {
    token = trimS(readFile(dataDir + "/token.txt"));
    std::string h = readFile(dataDir + "/history.txt"); size_t a = 0;
    while (a < h.size()) { size_t b = h.find('\n', a); if (b == std::string::npos) b = h.size(); std::string l = trimS(h.substr(a, b - a)); if (!l.empty() && history.size() < 8) history.push_back(l); a = b + 1; }
    std::string q = trimS(readFile(dataDir + "/query.txt")); if (!q.empty()) query = q;
  }
  void saveState() {
    FILE* f = fopen((dataDir + "/history.txt").c_str(), "wb"); if (f) { for (auto& h : history) fprintf(f, "%s\n", h.c_str()); fclose(f); }
    f = fopen((dataDir + "/query.txt").c_str(), "wb"); if (f) { fputs(query.c_str(), f); fclose(f); }
  }
  void remember(const std::string& key) {
    for (size_t i = 0; i < history.size(); i++) if (history[i] == key) { history.erase(history.begin() + i); break; }
    history.insert(history.begin(), key); if (history.size() > 8) history.resize(8); saveState();
  }

  // ---------- networking ----------
  enum Purpose { P_USER, P_SEARCH, P_REPO, P_CONTENTS, P_README, P_FILE };
  void request(Screen& s, const std::string& url, int purpose, bool raw = false) {
    int id = reqSeq++; out.push_back({id, url, raw}); bool known = false; for (auto& q : s.reqs) if (q.url == url) known = true; if (!known) s.reqs.push_back({url, purpose, raw}); pend.push_back({id, s.uid, purpose}); s.pending++; s.err.clear(); dirty = true;
  }
  Screen* byUid(int uid) { for (auto& s : st) if (s.uid == uid) return &s; return nullptr; }
  static std::string httpErr(const Resp& r) {
    if (!r.err.empty()) return "تعذّر الاتصال بالإنترنت (" + r.err + ")";
    if (r.status == 404) return "غير موجود. تأكد من الاسم.";
    if (r.status == 403 || r.status == 429) return "وصلت للحد: 60 طلب في الساعة بدون توكن. جرّب بعد شوية.";
    if (r.status == 422) return "طلب البحث غير صالح.";
    char b[64]; snprintf(b, sizeof b, "خطأ من الخادم (HTTP %d)", r.status); return b;
  }
  void onResponse(const Resp& r) {
    dirty = true; int purpose = -1, uid = 0;
    for (size_t i = 0; i < pend.size(); i++) if (pend[i].id == r.id) { purpose = pend[i].purpose; uid = pend[i].uid; pend.erase(pend.begin() + i); break; }
    Screen* s = byUid(uid); if (!s || purpose < 0) return; // screen already closed
    s->pending = std::max(0, s->pending - 1);
    bool ok = r.err.empty() && r.status >= 200 && r.status < 300;
    if (!ok) { if (purpose == P_README && s->k == S_DIR) return; s->err = httpErr(r); return; }
    if (purpose == P_FILE || (purpose == P_README && s->k == S_FILE)) { setFile(*s, r.body); return; }
    JVal j; if (!parseJson(r.body, j)) { s->err = "رد غير مفهوم من الخادم."; return; }
    if (purpose == P_USER || purpose == P_SEARCH) fillRepos(*s, purpose == P_SEARCH ? j["items"] : j);
    else if (purpose == P_REPO) {
      std::string d = j["description"].str(); s->info1 = d.empty() ? "بدون وصف" : d;
      s->info2 = "\xE2\x98\x85 " + kfmt(j["stargazers_count"].num()) + "    forks " + kfmt(j["forks_count"].num()) + "    issues " + kfmt(j["open_issues_count"].num());
      std::string lang = j["language"].str(); s->info3 = (lang.empty() ? std::string("") : lang + "    ") + "branch: " + j["default_branch"].str("main");
      if (!j["license"].isNull()) s->info3 += "    " + j["license"]["spdx_id"].str();
    } else if (purpose == P_CONTENTS) fillDir(*s, j);
  }
  void fillRepos(Screen& s, const JVal& arr) {
    s.items.clear();
    for (size_t i = 0; i < arr.size(); i++) {
      const JVal& r = arr[i]; Item it; it.icon = I_REPO; it.key = r["full_name"].str();
      it.title = s.k == S_LIST && s.crumb.rfind("@", 0) == 0 ? r["name"].str() : it.key;
      it.sub = r["description"].str(); it.lang = r["language"].str();
      it.right = "\xE2\x98\x85 " + kfmt(r["stargazers_count"].num());
      if (r["fork"].b) it.sub = "fork" + std::string(it.sub.empty() ? "" : "  \xC2\xB7  ") + it.sub;
      s.items.push_back(it);
    }
    if (s.items.empty()) s.err = "ما فيش مستودعات.";
  }
  void fillDir(Screen& s, const JVal& arr) {
    s.items.clear();
    if (s.path.empty()) { Item rd; rd.icon = I_BOOK; rd.title = "README"; rd.key = "#readme"; rd.sub = "اقرأ وصف المشروع"; s.items.push_back(rd); }
    if (!s.path.empty()) { Item up; up.icon = I_DIR; up.title = ".."; up.key = "#up"; s.items.push_back(up); }
    std::vector<Item> dirs, files;
    for (size_t i = 0; i < arr.size(); i++) {
      const JVal& e = arr[i]; Item it; it.title = e["name"].str(); it.key = e["path"].str(); std::string ty = e["type"].str();
      if (ty == "dir") { it.icon = I_DIR; dirs.push_back(it); }
      else if (ty == "submodule" || ty == "symlink") { it.icon = I_LINK; it.right = ty; files.push_back(it); }
      else { it.icon = I_FILE; it.size = e["size"].num(); it.right = sizefmt(it.size); it.sub = e["download_url"].str(); files.push_back(it); }
    }
    auto byName = [](const Item& a, const Item& b) { std::string x = a.title, y = b.title; for (auto& c : x) c = tolower(c); for (auto& c : y) c = tolower(c); return x < y; };
    std::sort(dirs.begin(), dirs.end(), byName); std::sort(files.begin(), files.end(), byName);
    for (auto& d : dirs) s.items.push_back(d); for (auto& f : files) s.items.push_back(f);
  }
  // text -> display lines (markdown-lite for .md, numbered code otherwise)
  void setFile(Screen& s, const std::string& body) {
    s.lines.clear(); s.scroll = 0;
    size_t probe = std::min<size_t>(body.size(), 8000);
    if (memchr(body.data(), 0, probe)) { s.err = "هذا ملف ثنائي (صورة أو برنامج) وما ينعرضش كنص."; return; }
    const int textW = W - 2 * MX - 60, codeW = W - 2 * MX - 150;
    bool inCode = false; int no = 0; size_t a = 0;
    size_t endAt = body.size(); if (endAt && body[endAt - 1] == '\n') endAt--;
    while (a <= endAt) {
      size_t b = body.find('\n', a); if (b == std::string::npos || b > endAt) b = endAt;
      std::string l = body.substr(a, b - a); if (!l.empty() && l.back() == '\r') l.pop_back();
      std::string ex; for (char c : l) { if (c == '\t') ex += "    "; else ex += c; } l = ex; no++;
      if (!s.md) {
        bool first = true; for (auto& piece : wrapLine(FONT_C, l, codeW)) { s.lines.push_back({L_CODE, piece, no, first}); first = false; }
      } else {
        std::string tl = trimS(l);
        if (tl.rfind("```", 0) == 0) { inCode = !inCode; a = b + 1; if (b >= endAt) break; continue; }
        int style = L_TEXT; std::string txt = l; const FFont* f = &FONT_S;
        if (inCode) { style = L_CODE; f = &FONT_C; }
        else if (tl.rfind("### ", 0) == 0 || tl.rfind("#### ", 0) == 0) { style = L_H3; txt = trimS(tl.substr(tl.find(' '))); f = &FONT_M; }
        else if (tl.rfind("## ", 0) == 0) { style = L_H2; txt = trimS(tl.substr(3)); f = &FONT_M; }
        else if (tl.rfind("# ", 0) == 0) { style = L_H1; txt = trimS(tl.substr(2)); f = &FONT_L; }
        else if (tl == "---" || tl == "***" || tl == "___") style = L_RULE;
        else if (tl.rfind("- ", 0) == 0 || tl.rfind("* ", 0) == 0) { style = L_BULLET; txt = trimS(tl.substr(2)); }
        else if (tl.rfind("> ", 0) == 0) { style = L_QUOTE; txt = trimS(tl.substr(2)); }
        else txt = tl;
        if (style != L_CODE) txt = stripMd(txt);
        if (style == L_RULE || txt.empty()) s.lines.push_back({style == L_RULE ? L_RULE : L_TEXT, "", no, true});
        else { bool first = true; for (auto& piece : wrapLine(*f, txt, style == L_CODE ? codeW : textW - (style == L_BULLET || style == L_QUOTE ? 50 : 0))) { s.lines.push_back({style, piece, no, first}); first = false; } }
      }
      a = b + 1; if (b >= endAt) break;
    }
    while (!s.lines.empty() && s.lines.back().s.empty() && s.lines.back().style == L_TEXT) s.lines.pop_back();
    s.fileMeta = sizefmt((long long)body.size());
  }
  static std::string stripMd(const std::string& in) {
    std::string o; for (size_t i = 0; i < in.size(); i++) {
      char c = in[i];
      if (c == '*' || c == '`') continue;
      if (c == '!' && i + 1 < in.size() && in[i + 1] == '[') continue;
      if (c == '[') { size_t e = in.find("](", i); size_t z = e == std::string::npos ? e : in.find(')', e); if (z != std::string::npos) { o += in.substr(i + 1, e - i - 1); i = z; continue; } }
      if (c == '|') { o += "  "; continue; }
      if (c == '<') { size_t z = in.find('>', i); if (z != std::string::npos && z - i < 80) { i = z; continue; } }
      o += c;
    }
    return o;
  }

  // ---------- navigation ----------
  void buildHome() {
    Screen& h = st[0]; h.items.clear();
    auto add = [&](int icon, const std::string& t, const std::string& sub, const std::string& key) { Item it; it.icon = icon; it.title = t; it.sub = sub; it.key = key; h.items.push_back(it); };
    add(I_EDIT, query.empty() ? "(فارغ)" : query, "اضغط X باش تكتب اسم مستخدم أو مستودع أو كلمة بحث", "#edit");
    add(I_USER, "افتح حساب مستخدم", "يعرض كل مستودعات الحساب", "#user");
    add(I_REPO, "افتح مستودع", "اكتب الاسم هكي: user/repo", "#repo");
    add(I_SEARCH, "ابحث عن مستودعات", "بحث في كل GitHub", "#search");
    add(I_STAR, "الأكثر نجوماً", "أشهر المشاريع في GitHub", "#popular");
    for (auto& k : history) { Item it; it.icon = k.rfind("u:", 0) == 0 ? I_USER : I_REPO; it.title = k.substr(2); it.key = k; it.sub = "آخر ما فتحت"; it.right = "#hist"; h.items.push_back(it); }
  }
  Screen& push(Kind k, const std::string& title, const std::string& crumb) { Screen s; s.k = k; s.uid = uidSeq++; s.title = title; s.crumb = crumb; st.push_back(s); dirty = true; return st.back(); }
  void openUser(const std::string& u) { remember("u:" + u); Screen& s = push(S_LIST, "مستودعات " + u, "@" + u); request(s, "https://api.github.com/users/" + urlEnc(u) + "/repos?sort=updated&per_page=100", P_USER); }
  void openSearch(const std::string& q, bool popular) {
    Screen& s = push(S_LIST, popular ? "الأكثر نجوماً" : "نتائج البحث: " + q, popular ? "" : "بحث في GitHub");
    std::string url = popular ? "https://api.github.com/search/repositories?q=stars:%3E100000&sort=stars&order=desc&per_page=60" : "https://api.github.com/search/repositories?q=" + urlEnc(q) + "&per_page=60";
    request(s, url, P_SEARCH);
  }
  void openRepo(const std::string& full, const std::string& path = "") {
    if (path.empty()) remember("r:" + full);
    Screen& s = push(S_DIR, full, path.empty() ? full : full + "/" + path); s.repo = full; s.path = path;
    if (path.empty()) request(s, "https://api.github.com/repos/" + full, P_REPO);
    else { Screen* root = nullptr; for (auto& x : st) if (x.k == S_DIR && x.repo == full && x.path.empty()) root = &x; if (root) { s.info1 = root->info1; s.info2 = root->info2; s.info3 = root->info3; } }
    request(s, "https://api.github.com/repos/" + full + "/contents/" + urlEnc(path, true), P_CONTENTS);
  }
  static bool isMd(const std::string& n) { std::string l = n; for (auto& c : l) c = tolower(c); return l.size() > 3 && (l.substr(l.size() - 3) == ".md" || (l.size() > 9 && l.substr(l.size() - 9) == ".markdown")); }
  void openFile(const std::string& repo, const Item& it) {
    if (it.size > 3 * 1024 * 1024) { showToast("الملف كبير بزاف (أكثر من 3 ميغا)."); return; }
    if (it.sub.empty()) { showToast("ما فيش رابط لهذا الملف."); return; }
    Screen& s = push(S_FILE, it.title, repo + "/" + it.key); s.repo = repo; s.path = it.key; s.md = isMd(it.title);
    request(s, it.sub, P_FILE, true);
  }
  void openReadme(const std::string& repo) { Screen& s = push(S_FILE, "README", repo + "/README"); s.repo = repo; s.md = true; request(s, "https://api.github.com/repos/" + repo + "/readme", P_README, true); }
  void retry(Screen& s) {
    if (s.pending) return;
    auto again = s.reqs; s.err.clear(); if (s.k == S_FILE) s.lines.clear(); else if (s.k != S_HOME) s.items.clear();
    for (auto& q : again) request(s, q.url, q.purpose, q.raw);
  }
  void showToast(const std::string& m) { toast = m; toastT = 3.f; dirty = true; }
  void back() {
    if (kb) { kb = false; dirty = true; return; }
    if (st.size() > 1) { st.pop_back(); if (st.back().k == S_HOME) buildHome(); dirty = true; }
  }
  void activate() {
    Screen& s = st.back();
    if (s.k == S_FILE || s.items.empty()) return;
    Item it = s.items[s.sel];
    if (s.k == S_HOME) {
      std::string q = trimS(query);
      if (it.key == "#edit") { kb = true; kr = 1; kc = 0; dirty = true; return; }
      if (it.key == "#popular") { openSearch("", true); return; }
      if (q.empty()) { showToast("اكتب اسم أول (اضغط على الخانة الأولى)."); return; }
      if (it.key == "#user") { std::string u = q.substr(0, q.find('/')); openUser(u); return; }
      if (it.key == "#repo") { if (q.find('/') == std::string::npos || q.back() == '/') { showToast("اسم المستودع لازم يكون هكي: user/repo"); return; } std::string r = q; size_t p2 = r.find('/', r.find('/') + 1); if (p2 != std::string::npos) r = r.substr(0, p2); openRepo(r); return; }
      if (it.key == "#search") { openSearch(q, false); return; }
      if (it.key.rfind("u:", 0) == 0) { openUser(it.key.substr(2)); return; }
      if (it.key.rfind("r:", 0) == 0) { openRepo(it.key.substr(2)); return; }
      return;
    }
    if (s.k == S_LIST) { openRepo(it.key); return; }
    if (s.k == S_DIR) {
      std::string repo = s.repo;
      if (it.key == "#readme") { openReadme(repo); return; }
      if (it.key == "#up") { back(); return; }
      if (it.icon == I_DIR) { openRepo(repo, it.key); return; }
      if (it.icon == I_FILE) { openFile(repo, it); return; }
      showToast("هذا رابط لمستودع ثاني (submodule)."); return;
    }
  }

  // ---------- keyboard ----------
  static const char* kbRow(int r, bool shift) {
    static const char* lo[4] = {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm_./"};
    static const char* up[4] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM_./"};
    return shift ? up[r] : lo[r];
  }
  void kbPress() {
    if (kr < 4) { if (query.size() < 80) query += kbRow(kr, kbShift)[kc]; }
    else if (kc == 0) kbShift = !kbShift;
    else if (kc == 1) { if (query.size() < 80) query += ' '; }
    else if (kc == 2) kbDel();
    else if (kc == 3) { query.clear(); }
    else { kb = false; saveState(); }
    buildHome(); dirty = true;
  }
  void kbDel() { if (!query.empty()) { size_t i = query.size() - 1; while (i > 0 && (query[i] & 0xC0) == 0x80) i--; query.erase(i); } buildHome(); dirty = true; }
  int kbCols(int r) { return r < 4 ? 10 : 5; }

  // ---------- input ----------
  void update(uint32_t held, float dt) {
    t += dt;
    if (toastT > 0) { toastT -= dt; if (toastT <= 0) dirty = true; }
    if (st.back().pending) dirty = true; // spinner
    uint32_t pressed = held & ~prevHeld;
    const uint32_t rep = B_UP | B_DOWN | B_LEFT | B_RIGHT | B_L1 | B_R1 | B_L2 | B_R2;
    for (int i = 0; i < 13; i++) {
      uint32_t m = 1u << i; if (!(rep & m)) continue;
      if (held & m) { if (pressed & m) repT[i] = 0.38f; else { repT[i] -= dt; if (repT[i] <= 0) { pressed |= m; repT[i] = 0.055f; } } }
    }
    prevHeld = held;
    if (pressed) { handle(pressed); dirty = true; }
  }
  int visibleRows() { Screen& s = st.back(); return (BOT - listTop(s)) / rowH(s); }
  int rowH(const Screen& s) { return s.k == S_DIR ? 66 : (s.k == S_HOME ? 104 : 100); }
  int listTop(const Screen& s) { return s.k == S_DIR ? TOP + 150 : TOP + 10; }
  int fileRows() { return (BOT - TOP - 70) / 34; }
  void handle(uint32_t p) {
    Screen& s = st.back();
    if (kb) {
      if (p & B_UP) { kr = (kr + 4) % 5; kc = std::min(kc, kbCols(kr) - 1); }
      if (p & B_DOWN) { kr = (kr + 1) % 5; kc = std::min(kc, kbCols(kr) - 1); }
      if (p & B_LEFT) kc = (kc + kbCols(kr) - 1) % kbCols(kr);
      if (p & B_RIGHT) kc = (kc + 1) % kbCols(kr);
      if (p & B_CROSS) kbPress();
      if (p & B_SQUARE) kbDel();
      if (p & B_TRI) { if (query.size() < 80) query += ' '; buildHome(); }
      if (p & (B_L1 | B_L2)) { kbShift = !kbShift; }
      if (p & (B_R1 | B_OPTIONS)) { kb = false; saveState(); }
      if (p & B_CIRCLE) { kb = false; saveState(); }
      return;
    }
    if (p & B_CIRCLE) { back(); return; }
    if (s.k == S_FILE) {
      if (p & B_SQUARE) { retry(s); return; }
      int page = fileRows() - 2, mx = std::max(0, (int)s.lines.size() - fileRows());
      if (p & B_DOWN) s.scroll++; if (p & B_UP) s.scroll--;
      if (p & (B_R1 | B_RIGHT)) s.scroll += page; if (p & (B_L1 | B_LEFT)) s.scroll -= page;
      if (p & B_R2) s.scroll = mx; if (p & B_L2) s.scroll = 0;
      s.scroll = std::max(0, std::min(mx, s.scroll));
      return;
    }
    if (p & B_TRI) { if (s.k == S_DIR) openReadme(s.repo); else if (s.k != S_HOME) { while (st.size() > 1) st.pop_back(); buildHome(); } return; }
    if (p & B_SQUARE) { if (s.k == S_HOME) { kb = true; kr = 1; kc = 0; } else retry(s); return; }
    if (p & B_OPTIONS) { while (st.size() > 1) st.pop_back(); buildHome(); return; }
    int n = (int)s.items.size(); if (!n) return;
    int vr = std::max(1, visibleRows());
    if (p & B_DOWN) s.sel = (s.sel + 1) % n;
    if (p & B_UP) s.sel = (s.sel + n - 1) % n;
    if (p & (B_R1 | B_RIGHT)) s.sel = std::min(n - 1, s.sel + vr);
    if (p & (B_L1 | B_LEFT)) s.sel = std::max(0, s.sel - vr);
    if (p & B_R2) s.sel = n - 1; if (p & B_L2) s.sel = 0;
    if (s.sel < s.top) s.top = s.sel; if (s.sel >= s.top + vr) s.top = s.sel - vr + 1;
    if (p & B_CROSS) activate();
  }

  // ---------- drawing ----------
  void icon(int ic, int x, int y, int sz, uint32_t c) { // x,y = top-left of an sz box
    float s = sz / 40.f; auto L = [&](float a, float b, float d, float e, float th = 3) { cv.line(x + a * s, y + b * s, x + d * s, y + e * s, th * s, c); };
    switch (ic) {
      case I_REPO: case I_BOOK: L(9, 5, 9, 35); L(9, 5, 31, 5); L(31, 5, 31, 30); L(9, 30, 31, 30); L(14, 30, 14, 37); L(14, 37, 17, 34); L(17, 34, 20, 37); L(20, 37, 20, 30); if (ic == I_BOOK) { L(15, 13, 26, 13, 2.5f); L(15, 19, 26, 19, 2.5f); } break;
      case I_DIR: cv.rrect(x + (int)(4 * s), y + (int)(9 * s), (int)(14 * s), (int)(8 * s), (int)(2 * s), c); cv.rrect(x + (int)(4 * s), y + (int)(13 * s), (int)(32 * s), (int)(21 * s), (int)(3 * s), c); break;
      case I_FILE: L(10, 4, 23, 4); L(23, 4, 31, 12); L(31, 12, 31, 36); L(31, 36, 10, 36); L(10, 36, 10, 4); L(23, 4, 23, 12); L(23, 12, 31, 12); break;
      case I_USER: { cv.circle(x + 20 * s, y + 13 * s, 7.5f * s, c, 3 * s); float px0 = 0, py0 = 0; for (int k = 0; k <= 16; k++) { float an = 3.14159f + k * 3.14159f / 16; float qx = 20 + std::cos(an) * 14, qy = 37 + std::sin(an) * 12; if (k) L(px0, py0, qx, qy); px0 = qx; py0 = qy; } break; }
      case I_SEARCH: cv.circle(x + 17 * s, y + 17 * s, 11 * s, c, 3.5f * s); L(25, 25, 35, 35, 4.5f); break;
      case I_STAR: { cv.text(FONT_L, x - (int)(2 * s), y - (int)(8 * s), "\xE2\x98\x85", c); break; }
      case I_EDIT: L(8, 32, 28, 12, 6); L(30, 10, 33, 7, 6); L(6, 35, 9, 31, 3); break;
      case I_CLOCK: cv.circle(x + 20 * s, y + 20 * s, 15 * s, c, 3 * s); L(20, 11, 20, 20); L(20, 20, 27, 24); break;
      case I_LINK: cv.circle(x + 14 * s, y + 20 * s, 8 * s, c, 3 * s); cv.circle(x + 26 * s, y + 20 * s, 8 * s, c, 3 * s); break;
    }
  }
  // PlayStation face buttons drawn as shapes (no emoji)
  void padBtn(int which, int cx, int cy, int r) {
    cv.circle(cx, cy, r, Col::PANEL2); float k = r * 0.48f;
    if (which == B_CROSS) { uint32_t c = RGB(124, 178, 232); cv.line(cx - k, cy - k, cx + k, cy + k, 3.5f, c); cv.line(cx - k, cy + k, cx + k, cy - k, 3.5f, c); }
    else if (which == B_CIRCLE) cv.circle(cx, cy, k + 1, RGB(255, 102, 102), 3.5f);
    else if (which == B_TRI) { uint32_t c = RGB(64, 226, 160); float h = k * 1.1f; cv.line(cx, cy - h, cx - h, cy + h * 0.7f, 3.5f, c); cv.line(cx - h, cy + h * 0.7f, cx + h, cy + h * 0.7f, 3.5f, c); cv.line(cx + h, cy + h * 0.7f, cx, cy - h, 3.5f, c); }
    else if (which == B_SQUARE) { uint32_t c = RGB(255, 105, 248); cv.line(cx - k, cy - k, cx + k, cy - k, 3.5f, c); cv.line(cx + k, cy - k, cx + k, cy + k, 3.5f, c); cv.line(cx + k, cy + k, cx - k, cy + k, 3.5f, c); cv.line(cx - k, cy + k, cx - k, cy - k, 3.5f, c); }
    else { const char* lb = which == B_L1 ? "L1" : which == B_R1 ? "R1" : which == B_OPTIONS ? "OPT" : "?"; cv.fill(cx - r, cy - r, 2 * r + 1, 2 * r + 1, Col::BG); cv.rrect(cx - r - 8, cy - r + 4, 2 * r + 16, 2 * r - 8, 8, Col::PANEL2); cv.textC(FONT_S, cx, cy - FONT_S.size / 2 - 4, lb, Col::TEXT); }
  }
  void hints(const std::vector<std::pair<int, std::string>>& h) {
    int x = W - MX, y = H - 70; // right-to-left
    for (auto& e : h) { int tw = Canvas::width(FONT_S, e.second); cv.textR(FONT_S, x, y - 15, e.second, Col::MUTED); x -= tw + 12; padBtn(e.first, x - 20, y, 20); x -= 40 + 48; }
  }
  void spinner(int cx, int cy, int r) {
    for (int i = 0; i < 10; i++) { float a = t * 6.f + i * 0.628f; float al = (i + 1) / 10.f; cv.circle(cx + std::cos(a) * r, cy + std::sin(a) * r, 5 + i * 0.5f, Canvas::mix(Col::BG, Col::ACCENT, al)); }
  }
  void header(const Screen& s) {
    cv.fill(0, 0, W, 150, Col::PANEL); cv.fill(0, 150, W, 2, Col::BORDER);
    // brand (left, LTR)
    cv.circle(MX + 30, 75, 30, Col::ACCENT); icon(I_REPO, MX + 10, 55, 40, Col::TEXT);
    cv.text(FONT_L, MX + 80, 44, "RepoView", Col::TEXT);
    cv.text(FONT_S, MX + 84, 104, "GitHub \xC2\xB7 PS4", Col::MUTED);
    // title (right, RTL)
    cv.textR(FONT_M, W - MX, 46, s.title, Col::TEXT, 1000);
    if (!s.crumb.empty() && s.k != S_HOME && s.crumb != s.title) cv.textR(FONT_S, W - MX, 92, s.crumb, Col::MUTED, 1000);
    else if (s.k == S_HOME) cv.textR(FONT_S, W - MX, 92, token.empty() ? "بدون توكن: 60 طلب في الساعة" : "التوكن مفعّل: 5000 طلب في الساعة", Col::MUTED);
  }
  void drawList(Screen& s) {
    int y0 = listTop(s), rh = rowH(s), vr = (BOT - y0) / rh, n = (int)s.items.size();
    bool rtl = s.k == S_HOME;
    for (int i = s.top; i < std::min(n, s.top + vr); i++) {
      const Item& it = s.items[i]; int y = y0 + (i - s.top) * rh; bool sel = i == s.sel;
      int x = MX, w = W - 2 * MX;
      if (sel) { cv.frame(x - 6, y - 3, w + 12, rh - 6 + 6, 14, 3, Col::ACCENT, Col::SEL); }
      else cv.rrect(x, y, w, rh - 6, 12, (s.k == S_HOME && it.right == "#hist") ? Col::BG : Col::PANEL);
      uint32_t ic = it.icon == I_DIR ? RGB(84, 174, 255) : it.icon == I_STAR ? Col::YELLOW : sel ? Col::TEXT : Col::MUTED;
      int isz = rh >= 90 ? 44 : 34, iy = y + (rh - 6 - isz) / 2;
      if (rtl) {
        icon(it.icon, x + w - 30 - isz, iy, isz, ic);
        int tx = x + w - 60 - isz;
        if (it.key == "#edit") { // text field look
          cv.rrect(x + 24, y + 14, w - 120 - isz, 48, 8, Col::BG);
          cv.text(FONT_M, x + 40, y + 20, it.title, Col::TEXT, w - 200);
          if (std::fmod(t, 1.f) < 0.6f || !sel) { int cx = x + 44 + Canvas::width(FONT_M, it.title); if (sel) cv.fill(cx, y + 22, 3, 34, Col::ACCENT); }
          cv.textR(FONT_S, tx, y + 66, it.sub, Col::MUTED, w - 140);
        } else {
          bool ltr = !hasRtl(it.title);
          if (ltr) cv.textR(FONT_M, tx, y + 14, it.title, Col::TEXT, w - 200); else cv.textR(FONT_M, tx, y + 14, it.title, Col::TEXT, w - 200);
          cv.textR(FONT_S, tx, y + 60, it.sub, Col::MUTED, w - 200);
        }
      } else {
        icon(it.icon, x + 26, iy, isz, ic);
        int tx = x + 40 + isz, rw = it.right.empty() ? 0 : Canvas::width(FONT_S, it.right) + 30;
        if (s.k == S_DIR) {
          cv.text(FONT_M, tx, y + (rh - 6 - FONT_M.size) / 2 - 4, it.title, Col::TEXT, w - 160 - rw);
          if (!it.right.empty()) cv.textR(FONT_S, x + w - 28, y + (rh - 6 - FONT_S.size) / 2 - 2, it.right, Col::MUTED);
          if (it.key == "#readme") cv.text(FONT_S, tx + Canvas::width(FONT_M, it.title) + 30, y + (rh - 6 - FONT_S.size) / 2 - 2, it.sub, Col::MUTED);
        } else {
          cv.text(FONT_M, tx, y + 12, it.title, sel ? Col::TEXT : RGB(88, 166, 255), w - 200 - rw);
          int sx = tx;
          if (!it.lang.empty()) { cv.circle(sx + 9, y + 72, 8, langColor(it.lang)); sx = cv.text(FONT_S, sx + 26, y + 57, it.lang, Col::MUTED) + 28; }
          std::string sub = it.sub.empty() ? "بدون وصف" : it.sub; int maxw = x + w - 30 - rw - sx;
          if (hasRtl(sub)) cv.textR(FONT_S, x + w - 30 - rw, y + 57, sub, Col::MUTED, maxw); else cv.text(FONT_S, sx, y + 57, sub, Col::MUTED, maxw);
          cv.textR(FONT_S, x + w - 28, y + 16, it.right, Col::YELLOW);
        }
      }
    }
    if (s.k == S_HOME && (int)s.items.size() > 5 && s.top <= 5 && s.top + vr > 5) { int y = y0 + (5 - s.top) * rh - 4; cv.fill(MX, y - 2, W - 2 * MX, 2, Col::BORDER); }
    // scrollbar
    if (n > vr) { int bh = BOT - y0, th = std::max(40, bh * vr / n), ty = y0 + (bh - th) * s.top / std::max(1, n - vr); cv.rrect(W - MX + 30, y0, 8, bh, 4, Col::PANEL2); cv.rrect(W - MX + 30, ty, 8, th, 4, Col::MUTED); }
    if (n) { char b[48]; snprintf(b, sizeof b, "%d / %d", s.sel + 1, n); cv.text(FONT_S, MX, H - 85, b, Col::MUTED); }
  }
  void drawRepoHeader(Screen& s) {
    int y = TOP; cv.rrect(MX, y, W - 2 * MX, 130, 14, Col::PANEL);
    if (s.info1.empty()) { cv.text(FONT_S, MX + 30, y + 50, "...", Col::MUTED); return; }
    if (hasRtl(s.info1)) cv.textR(FONT_M, W - MX - 30, y + 14, s.info1, Col::TEXT, W - 2 * MX - 60); else cv.text(FONT_M, MX + 30, y + 14, s.info1, Col::TEXT, W - 2 * MX - 60);
    cv.text(FONT_S, MX + 30, y + 58, s.info2, Col::YELLOW);
    cv.text(FONT_S, MX + 30, y + 92, s.info3, Col::MUTED);
  }
  void drawFile(Screen& s) {
    int y0 = TOP, rows = fileRows(), lh = 34;
    cv.rrect(MX, y0, W - 2 * MX, BOT - y0, 14, Col::PANEL);
    bool code = !s.md;
    if (code) cv.fill(MX + 110, y0 + 10, 2, BOT - y0 - 20, Col::BORDER);
    int y = y0 + 20;
    for (int i = s.scroll; i < std::min((int)s.lines.size(), s.scroll + rows); i++, y += lh) {
      const Line& l = s.lines[i];
      if (l.style == L_CODE) {
        if (code) { if (l.first) { char b[16]; snprintf(b, sizeof b, "%d", l.no); cv.textR(FONT_C, MX + 92, y, b, RGB(110, 118, 129)); } cv.text(FONT_C, MX + 135, y, l.s, Col::TEXT); }
        else { cv.fill(MX + 30, y - 2, W - 2 * MX - 60, lh, Col::BG); cv.text(FONT_C, MX + 50, y + 2, l.s, RGB(201, 209, 217)); }
        continue;
      }
      const FFont& f = l.style == L_H1 ? FONT_L : (l.style == L_H2 || l.style == L_H3) ? FONT_M : FONT_S;
      uint32_t c = l.style == L_H1 ? Col::TEXT : l.style == L_H2 ? RGB(121, 192, 255) : l.style == L_H3 ? Col::TEXT : l.style == L_QUOTE ? Col::MUTED : Col::TEXT;
      int ty = y + (lh - f.size) / 2 - 4; if (l.style == L_H1) ty -= 2;
      if (l.style == L_RULE) { cv.fill(MX + 30, y + lh / 2, W - 2 * MX - 60, 2, Col::BORDER); continue; }
      bool rtl = hasRtl(l.s); int L0 = MX + 30, R0 = W - MX - 30;
      int ind = (l.style == L_BULLET || l.style == L_QUOTE) ? 50 : 0;
      if (l.style == L_BULLET && l.first) { if (rtl) cv.circle(R0 - 18, y + lh / 2, 5, Col::MUTED); else cv.circle(L0 + 18, y + lh / 2, 5, Col::MUTED); }
      if (l.style == L_QUOTE) { if (rtl) cv.fill(R0 - 20, y, 4, lh, Col::BORDER); else cv.fill(L0 + 16, y, 4, lh, Col::BORDER); }
      if (rtl) cv.textR(f, R0 - ind, ty, l.s, c); else cv.text(f, L0 + ind, ty, l.s, c);
    }
    int n = (int)s.lines.size();
    if (n > rows) { int bh = BOT - y0 - 20, th = std::max(40, bh * rows / n), tyb = y0 + 10 + (bh - th) * s.scroll / std::max(1, n - rows); cv.rrect(W - MX + 30, y0 + 10, 8, bh, 4, Col::PANEL2); cv.rrect(W - MX + 30, tyb, 8, th, 4, Col::MUTED); }
    if (n) { char b[96]; snprintf(b, sizeof b, "%d-%d / %d", s.lines[s.scroll].no, s.lines[std::min(n, s.scroll + rows) - 1].no, s.lines.back().no); cv.text(FONT_S, MX, H - 85, b, Col::MUTED); cv.text(FONT_S, MX + 260, H - 85, "\xC2\xB7  " + s.fileMeta, Col::MUTED); }
  }
  void drawKeyboard() {
    cv.fill(0, 0, W, H, Col::BG);
    int pw = 1300, px0 = (W - pw) / 2, py0 = 170;
    cv.textR(FONT_M, px0 + pw, py0 - 10, "اكتب الاسم", Col::TEXT);
    cv.frame(px0, py0 + 50, pw, 90, 12, 3, Col::ACCENT, Col::PANEL);
    int ex = cv.text(FONT_L, px0 + 30, py0 + 66, query, Col::TEXT, pw - 80);
    if (std::fmod(t, 1.f) < 0.6f) cv.fill(ex + 4, py0 + 68, 4, 52, Col::ACCENT);
    int ky = py0 + 190, kw = 118, kh = 96, gap = 12;
    for (int r = 0; r < 4; r++) {
      const char* row = kbRow(r, kbShift); int rx = px0 + (pw - (10 * kw + 9 * gap)) / 2;
      for (int c = 0; c < 10; c++) {
        bool sel = kr == r && kc == c; int x = rx + c * (kw + gap), y = ky + r * (kh + gap);
        if (sel) cv.frame(x, y, kw, kh, 12, 3, Col::ACCENT, Col::SEL); else cv.rrect(x, y, kw, kh, 12, Col::PANEL2);
        char ch[2] = {row[c], 0}; cv.textC(FONT_L, x + kw / 2, y + 18, ch, Col::TEXT);
      }
    }
    const char* sp[5] = {kbShift ? "abc" : "ABC", "مسافة", "مسح حرف", "مسح الكل", "تم"};
    int sw[5] = {170, 380, 230, 230, 232}, x = px0 + (pw - (10 * kw + 9 * gap)) / 2, y = ky + 4 * (kh + gap);
    for (int c = 0; c < 5; c++) {
      bool sel = kr == 4 && kc == c; uint32_t bg = c == 4 ? Col::GREEN : Col::PANEL2;
      if (sel) cv.frame(x, y, sw[c], kh, 12, 3, Col::ACCENT, c == 4 ? RGB(35, 134, 54) : Col::SEL); else cv.rrect(x, y, sw[c], kh, 12, c == 4 ? RGB(35, 134, 54) : bg);
      cv.textC(FONT_M, x + sw[c] / 2, y + 28, sp[c], Col::TEXT); x += sw[c] + gap;
    }
    hints({{B_CROSS, "اختيار"}, {B_SQUARE, "مسح"}, {B_TRI, "مسافة"}, {B_L1, "أحرف كبيرة"}, {B_R1, "تم"}, {B_CIRCLE, "رجوع"}});
  }
  void render() {
    dirty = false; cv.clear(Col::BG);
    if (kb) { drawKeyboard(); return; }
    Screen& s = st.back(); header(s);
    if (s.k == S_DIR) drawRepoHeader(s);
    if (s.k == S_FILE) drawFile(s); else drawList(s);
    if (s.pending && (s.k == S_FILE ? s.lines.empty() : s.items.empty())) { spinner(W / 2, 560, 40); cv.textC(FONT_M, W / 2, 630, "جاري التحميل...", Col::MUTED); }
    else if (s.pending) spinner(W - MX - 30, 180, 14);
    if (!s.err.empty()) { int bw = std::min(W - 2 * MX, Canvas::width(FONT_M, s.err) + 80); cv.rrect((W - bw) / 2, 520, bw, 100, 16, RGB(73, 27, 30)); cv.textC(FONT_M, W / 2, 550, s.err, RGB(255, 180, 175)); }
    if (toastT > 0) { int bw = Canvas::width(FONT_M, toast) + 80; cv.rrect((W - bw) / 2, BOT - 120, bw, 80, 16, Col::PANEL2); cv.textC(FONT_M, W / 2, BOT - 98, toast, Col::TEXT); }
    switch (s.k) {
      case S_HOME: hints({{B_CROSS, "فتح"}, {B_SQUARE, "كتابة"}, {B_CIRCLE, "رجوع"}}); break;
      case S_LIST: hints({{B_CROSS, "فتح المستودع"}, {B_L1, "صفحة"}, {B_SQUARE, "تحديث"}, {B_TRI, "الرئيسية"}, {B_CIRCLE, "رجوع"}}); break;
      case S_DIR: hints({{B_CROSS, "فتح"}, {B_TRI, "README"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}}); break;
      case S_FILE: hints({{B_L1, "صفحة"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}}); break;
    }
  }
};
