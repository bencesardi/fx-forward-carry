// Forward carry calculator: Win32 window. Spot, dates and forward points in, value dates and annualised yields out.
// The table is recalculated after every change. The program reads and writes no files and uses no network.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <commctrl.h>
#include <ctime>
#include <string>
#include "report.h"
using namespace carry;

enum { ID_PAIR = 101, ID_SPOT, ID_TRADE, ID_QUOTED, ID_POINTS, ID_LIST, ID_NOTES, ID_LABEL };
static const wchar_t kSample[] =  // one line for every usual tenor from ON to 1Y
    L"ON\t0.28\t1.72\r\nTN\t0.20\t0.40\r\n1W\t4.10\t5.90\r\n2W\t18.50\t22.30\r\n3W\t36.00\t41.00\r\n"
    L"1M\t59.60\t65.40\r\n2M\t82.00\t92.00\r\n3M\t98.20\t112.60\r\n4M\t100.40\t121.60\r\n5M\t101.20\t129.80\r\n6M\t101.50\t138.00\r\n"
    L"7M\t99.00\t146.00\r\n8M\t97.00\t153.00\r\n9M\t94.50\t160.50\r\n10M\t91.80\t168.20\r\n11M\t88.60\t176.40\r\n1Y\t85.12\t184.88";
static const char kSampleSpot[] = "343.93";
static const char kSampleNote[] = "These are sample numbers, not market data. Type or paste your own.";

static HWND g_main, g_pair, g_spot, g_trade, g_quoted, g_points, g_list, g_notes, g_label[5];
static bool g_filling = true;  // the program itself is changing a field
static std::vector<Quote> g_sample;   // the sample lines, to tell which of them are still in place
static HWND g_focus;                  // the field to return to when the window becomes active again
static Pair g_shownPair;              // what the table shows now, to notice when the trade date rolls
static int g_shownTrade;
static std::string g_shortPoints;        // the pair and its ON and TN points
static int g_pointsDay, g_pointsRolled;  // trade date when these last changed, and the one before if it had just rolled
static bool g_ownTrade, g_ownQuoted;  // the user has set the date
static double g_dpi = 1;
static int S(int v) { return (int)(v * g_dpi + 0.5); }
static std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }  // ASCII only

static std::string textOf(HWND h) {
    std::wstring w(GetWindowTextLengthW(h) + 1, L'\0');
    w.resize(GetWindowTextW(h, &w[0], (int)w.size()));
    std::string s;
    for (wchar_t c : w) s += c == 0x2212 || c == 0x2013 ? '-' : c == 0xA0 || c == 0x202F ? ' ' : c < 128 ? (char)c : '?';
    return s;
}
static std::string trimmed(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
static int dateOf(HWND h) {
    SYSTEMTIME t{};
    DateTime_GetSystemtime(h, &t);
    return toDays(t.wYear, t.wMonth, t.wDay);
}
static std::vector<Quote> parseLines(const std::string& text, std::string* skipped = nullptr, int* nSkipped = nullptr) {
    std::vector<Quote> r;
    for (size_t a = 0, b; a < text.size(); a = b + 1) {
        b = std::min(text.find('\n', a), text.size());
        const std::string line = trimmed(text.substr(a, b - a));
        Quote q;
        if (line.empty()) continue;
        if (parseQuote(line, q)) r.push_back(q);
        else if (skipped && ++*nSkipped <= 3) *skipped += (skipped->empty() ? "" : "; ") + line.substr(0, 40);
    }
    return r;
}
// The note on the sample numbers: where they still stand.
static std::string sampleNote(const std::vector<Quote>& quotes, bool spot) {
    std::vector<std::string> left;
    for (const Quote& q : quotes)
        for (const Quote& s : g_sample)
            if (q.tenor == s.tenor && q.bid == s.bid && q.offer == s.offer) { left.push_back(q.tenor); break; }
    if (left.size() == quotes.size()) return kSampleNote;
    if (spot) left.insert(left.begin(), "spot");
    return left.empty() ? "" : "Still sample numbers, not market data: " + join(left) + ". Type your own, or delete the lines you do not need.";
}
static void setDate(HWND h, int z) {
    if (dateOf(h) == z) return;
    Ymd d = fromDays(z);
    SYSTEMTIME t{}; t.wYear = (WORD)d.y; t.wMonth = (WORD)d.m; t.wDay = (WORD)d.d;
    const bool was = g_filling;
    g_filling = true;
    DateTime_SetSystemtime(h, GDT_VALID, &t);
    g_filling = was;
}

static void layout() {
    RECT r{};
    if (!g_notes || !GetClientRect(g_main, &r)) return;
    const int M = S(16), G = S(12), L = S(20), H = S(28), W = r.right - 2 * M;
    // Top row: pair, spot, trade date, quote day.
    const int f = (W - 3 * G) / 4;
    HWND top[] = {g_pair, g_spot, g_trade, g_quoted};
    for (int i = 0; i < 4; ++i) {
        MoveWindow(g_label[i], M + i * (f + G), M, f, L, TRUE);
        MoveWindow(top[i], M + i * (f + G), M + L, f, H, TRUE);
    }
    // The notes get the space they need, but the table keeps some too.
    std::wstring text(GetWindowTextLengthW(g_notes) + 1, L'\0');
    GetWindowTextW(g_notes, &text[0], (int)text.size());
    RECT need{0, 0, W, 0};
    HDC dc = GetDC(g_notes);
    HGDIOBJ old = SelectObject(dc, (HFONT)SendMessageW(g_notes, WM_GETFONT, 0, 0));
    DrawTextW(dc, text.c_str(), -1, &need, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, old);
    ReleaseDC(g_notes, dc);
    const int y = M + L + H + G, notes = std::max(S(100), std::min((int)need.bottom + S(4), (int)r.bottom - y - L - S(200)));
    const int body = r.bottom - y - L - G - notes - M / 2, in = S(230);
    MoveWindow(g_label[4], M, y, W, L, TRUE);
    MoveWindow(g_points, M, y + L, in, body, TRUE);
    MoveWindow(g_list, M + in + G, y + L, W - in - G, body, TRUE);
    MoveWindow(g_notes, M, r.bottom - M / 2 - notes, W, notes, TRUE);
    const int lw = W - in - G - GetSystemMetrics(SM_CXVSCROLL) - 4;
    const int share[] = {12, 28, 12, 16, 16, 16};
    for (int i = 0; i < 6; ++i) ListView_SetColumnWidth(g_list, i, lw * share[i] / 100);
}

static void notes(const std::string& s) {
    SetWindowTextW(g_notes, widen(s).c_str());
    layout();
    InvalidateRect(g_notes, nullptr, TRUE);
}

static void recalculate() {
    SendMessageW(g_list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g_list);
    SendMessageW(g_list, WM_SETREDRAW, TRUE, 0);
    g_shownTrade = 0;
    Input in;
    if (!parsePair(trimmed(textOf(g_pair)), in.pair)) return notes("Not a currency pair. Example: usd/huf");
    // The dates follow the clock until the user sets them.
    const long long now = (long long)std::time(nullptr);
    const int today = tradeDate(now, in.pair);
    std::string skipped, shortPoints = in.pair.base + in.pair.quote;
    int nSkipped = 0;
    in.quotes = parseLines(textOf(g_points), &skipped, &nSkipped);
    for (const Quote& q : in.quotes)
        if (q.tenor == "ON" || q.tenor == "TN") shortPoints += " " + q.tenor + " " + std::to_string(q.bid) + " " + std::to_string(q.offer);
    if (shortPoints != g_shortPoints) { g_shortPoints = shortPoints; g_pointsDay = today; g_pointsRolled = justRolledFrom(now, in.pair); }
    if (!g_ownTrade) setDate(g_trade, today);
    in.trade = dateOf(g_trade);
    // ON and TN points typed before the day rolled keep their day.
    if (!g_ownQuoted) setDate(g_quoted, g_ownTrade ? in.trade : g_pointsDay);
    in.quoted = dateOf(g_quoted);
    if (!g_ownTrade && !g_ownQuoted && g_pointsDay == today) in.rolledFrom = g_pointsRolled;
    g_shownPair = in.pair; g_shownTrade = in.trade;
    if (weekday(in.trade) == SAT || weekday(in.trade) == SUN) return notes("The trade date is on a weekend.");
    if (!num(trimmed(textOf(g_spot)), in.spot) || in.spot <= 0) return notes("Enter the spot rate with a decimal point, for example 343.93");

    if (in.quotes.empty()) return notes("Enter the forward points with a decimal point, one line for each tenor: tenor, bid, offer. Example: 1M 59.6 65.4\n"
                                        "Tenors: ON, TN, SW, 1W to 52W, 1M to 12M, 1Y.");
    const Report r = makeReport(in);
    SendMessageW(g_list, WM_SETREDRAW, FALSE, 0);
    int i = 0;
    for (const Row& x : r.rows) {
        std::wstring cell[6] = {widen(x.tenor), L"-", L"-", L"-", L"-", L"-"};
        if (x.days) {
            cell[1] = widen(dateText(x.end));
            cell[2] = std::to_wstring(x.days);
            int c = 3;
            for (double v : {x.bid, x.offer, x.mid}) { wchar_t b[64]; swprintf(b, 64, L"%.2f", v); cell[c++] = b; }
        }
        LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = i; it.pszText = &cell[0][0];
        ListView_InsertItem(g_list, &it);
        for (int c = 1; c < 6; ++c) ListView_SetItemText(g_list, i, c, &cell[c][0]);
        ++i;
    }
    SendMessageW(g_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_list, nullptr, TRUE);
    char head[160];
    std::snprintf(head, sizeof head, "%s/%s   Spot: %g   Scale: 1/%g   Trade date: %s   Spot date: %s", upper(in.pair.base).c_str(), upper(in.pair.quote).c_str(),
                  in.spot, r.scale.div, dateText(in.trade).c_str(), dateText(r.spotDay).c_str());
    std::string m = head;
    const std::string sample = sampleNote(in.quotes, trimmed(textOf(g_spot)) == kSampleSpot);
    if (!sample.empty()) m += "\n" + sample;
    for (const std::string& n : r.notes) m += "\n" + n;
    if (nSkipped) m += "\nLines not read (" + std::to_string(nSkipped) + "), each needs a tenor, a bid and an offer not below the bid, with decimal points and no spaces inside the numbers: " + skipped;
    notes(m);
}

static RECT workArea() {
    MONITORINFO mi{sizeof mi, {}, {}, 0};
    if (!GetMonitorInfoW(MonitorFromWindow(g_main, MONITOR_DEFAULTTONEAREST), &mi)) SystemParametersInfoW(SPI_GETWORKAREA, 0, &mi.rcWork, 0);
    return mi.rcWork;
}

static LRESULT CALLBACK mainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SIZE: layout(); return 0;
    case WM_COMMAND:
        if (HIWORD(w) == EN_CHANGE && !g_filling) recalculate();
        return 0;
    case WM_TIMER: {  // the trade date rolls while the window is open
        const long long now = (long long)std::time(nullptr);
        if (g_shownTrade && !g_ownTrade && tradeDate(now, g_shownPair) != g_shownTrade) recalculate();
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(w) == WA_INACTIVE && IsChild(h, GetFocus())) g_focus = GetFocus();
        break;
    case WM_SETFOCUS: SetFocus(g_focus); return 0;
    case WM_NOTIFY: {
        const NMHDR* n = (const NMHDR*)l;
        if (n->code == DTN_DATETIMECHANGE && !g_filling) {
            (n->idFrom == ID_TRADE ? g_ownTrade : g_ownQuoted) = true;
            recalculate();
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC: SetBkMode((HDC)w, TRANSPARENT); return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_GETMINMAXINFO: {
        const RECT a = workArea();
        ((MINMAXINFO*)l)->ptMinTrackSize = {std::min<LONG>(S(740), a.right - a.left), std::min<LONG>(S(480), a.bottom - a.top)};
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int cmd) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    HDC dc = GetDC(nullptr); g_dpi = GetDeviceCaps(dc, LOGPIXELSX) / 96.0; ReleaseDC(nullptr, dc);
    INITCOMMONCONTROLSEX ic{sizeof ic, ICC_LISTVIEW_CLASSES | ICC_DATE_CLASSES}; InitCommonControlsEx(&ic);

    WNDCLASSW wc{};
    wc.hInstance = hi; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpfnWndProc = mainProc; wc.lpszClassName = L"ForwardCarryManual"; RegisterClassW(&wc);
    g_main = CreateWindowW(wc.lpszClassName, L"FX forward carry calculator", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, S(800), S(690), nullptr, nullptr, hi, nullptr);
    // The whole window has to be on the screen: it is moved, and made smaller if it still does not fit.
    RECT at{};
    const RECT area = workArea();
    if (GetWindowRect(g_main, &at)) {
        const LONG width = std::min(at.right - at.left, area.right - area.left), height = std::min(at.bottom - at.top, area.bottom - area.top);
        const LONG x = std::max(area.left, std::min(at.left, area.right - width)), y = std::max(area.top, std::min(at.top, area.bottom - height));
        SetWindowPos(g_main, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    }

    auto child = [&](DWORD ex, const wchar_t* cls, const wchar_t* txt, DWORD st, int id) {
        return CreateWindowExW(ex, cls, txt, WS_CHILD | WS_VISIBLE | st, 0, 0, 0, 0, g_main, (HMENU)(INT_PTR)id, hi, nullptr);
    };
    const wchar_t* label[] = {L"Currency pair", L"Spot", L"Trade date", L"Quote day (ON, TN)", L"Forward points: tenor, bid, offer"};
    for (int i = 0; i < 5; ++i) g_label[i] = child(0, L"STATIC", label[i], SS_NOPREFIX, ID_LABEL + i);
    g_pair = child(WS_EX_CLIENTEDGE, L"EDIT", L"usd/huf", WS_TABSTOP | ES_AUTOHSCROLL, ID_PAIR);
    g_spot = child(WS_EX_CLIENTEDGE, L"EDIT", widen(kSampleSpot).c_str(), WS_TABSTOP | ES_AUTOHSCROLL, ID_SPOT);
    g_trade = child(0, DATETIMEPICK_CLASSW, L"", WS_TABSTOP | DTS_SHORTDATEFORMAT, ID_TRADE);
    g_quoted = child(0, DATETIMEPICK_CLASSW, L"", WS_TABSTOP | DTS_SHORTDATEFORMAT, ID_QUOTED);
    for (HWND x : {g_trade, g_quoted}) DateTime_SetFormat(x, L"yyyy-MM-dd");
    g_points = child(WS_EX_CLIENTEDGE, L"EDIT", kSample, WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, ID_POINTS);
    HWND list = child(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_NOSORTHEADER, ID_LIST);
    ListView_SetExtendedListViewStyle(list, LVS_EX_GRIDLINES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    LVCOLUMNW c{}; c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT; c.cx = 80;
    int col = 0;
    for (auto t : {L"Tenor", L"Value date", L"Days", L"Bid %", L"Offer %", L"Mid %"}) {
        c.fmt = col < 2 ? LVCFMT_LEFT : LVCFMT_RIGHT;
        c.pszText = (LPWSTR)t;
        ListView_InsertColumn(list, col++, &c);
    }
    g_list = list;
    g_notes = child(0, L"STATIC", L"", SS_NOPREFIX, ID_NOTES);

    HFONT f = CreateFontW(-S(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    for (HWND x : {g_label[0], g_label[1], g_label[2], g_label[3], g_label[4], g_pair, g_spot, g_trade, g_quoted, g_points, g_list, g_notes})
        SendMessageW(x, WM_SETFONT, (WPARAM)f, TRUE);
    const int tabs[] = {22, 54};  // dialog units: tenor, bid, offer under each other
    SendMessageW(g_points, EM_SETTABSTOPS, 2, (LPARAM)tabs);
    g_filling = false;
    g_sample = parseLines(textOf(g_points));
    g_focus = g_pair;
    recalculate();
    SetTimer(g_main, 1, 30000, nullptr);
    ShowWindow(g_main, cmd);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        // In the points field Tab inserts a tab, as in the sample; Ctrl+Tab and Shift+Tab leave the field.
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_TAB && msg.hwnd == g_points) {
            const bool back = GetKeyState(VK_SHIFT) < 0;
            if (back || GetKeyState(VK_CONTROL) < 0) SetFocus(GetNextDlgTabItem(g_main, g_points, back));
            else SendMessageW(g_points, EM_REPLACESEL, TRUE, (LPARAM)L"\t");
            continue;
        }
        if (!IsDialogMessageW(g_main, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    return 0;
}
