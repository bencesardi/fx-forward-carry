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
static const wchar_t kSample[] = L"ON\t0.28\t1.72\r\nTN\t0.20\t0.40\r\n1W\t4.10\t5.90\r\n1M\t59.60\t65.40\r\n3M\t98.20\t112.60\r\n6M\t101.50\t138.00\r\n1Y\t85.12\t184.88";
static const char kSampleNote[] = "These are sample numbers, not market data. Type or paste your own.";

static HWND g_main, g_pair, g_spot, g_trade, g_quoted, g_points, g_list, g_notes, g_label[5];
static bool g_filling = true;  // the program itself is changing a field
static bool g_sample = true;   // the sample numbers are still in place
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
    Input in;
    if (!parsePair(trimmed(textOf(g_pair)), in.pair)) return notes("Not a currency pair. Example: usd/huf");
    // The dates follow the clock until the user sets them.
    const long long now = (long long)std::time(nullptr);
    if (!g_ownTrade) setDate(g_trade, tradeDate(now, in.pair));
    in.trade = dateOf(g_trade);
    if (!g_ownQuoted) setDate(g_quoted, in.trade);
    in.quoted = quoteTradeDay(dateOf(g_quoted));
    if (!g_ownTrade && !g_ownQuoted) in.rolledFrom = justRolledFrom(now, in.pair);
    if (weekday(in.trade) == SAT || weekday(in.trade) == SUN) return notes("The trade date is on a weekend.");
    if (!num(trimmed(textOf(g_spot)), in.spot) || in.spot <= 0) return notes("Enter the spot rate with a decimal point, for example 343.93");

    std::string skipped, text = textOf(g_points) + "\n";
    int nSkipped = 0;
    for (size_t a = 0, b; (b = text.find('\n', a)) != std::string::npos; a = b + 1) {
        const std::string line = trimmed(text.substr(a, b - a));
        Quote q;
        if (line.empty()) continue;
        if (parseQuote(line, q)) in.quotes.push_back(q);
        else if (++nSkipped <= 3) skipped += (skipped.empty() ? "" : "; ") + line.substr(0, 40);
    }
    if (in.quotes.empty()) return notes("Enter the forward points, one line for each tenor: tenor, bid, offer. Example: 1M 59.6 65.4\n"
                                        "Tenors: ON, TN, SW, 1W to 52W, 1M to 12M, 1Y.");
    const Report r = makeReport(in);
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
    char head[160];
    std::snprintf(head, sizeof head, "%s/%s   Spot: %g   Scale: 1/%g   Trade date: %s   Spot date: %s", upper(in.pair.base).c_str(), upper(in.pair.quote).c_str(),
                  in.spot, r.scale.div, dateText(in.trade).c_str(), dateText(r.spotDay).c_str());
    std::string m = head;
    if (g_sample) m += std::string("\n") + kSampleNote;
    for (const std::string& n : r.notes) m += "\n" + n;
    if (nSkipped) m += "\nLines not read (" + std::to_string(nSkipped) + "), each needs a tenor, a bid and an offer not below the bid: " + skipped;
    notes(m);
}

static LRESULT CALLBACK mainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SIZE: layout(); return 0;
    case WM_COMMAND:
        if (HIWORD(w) == EN_CHANGE && !g_filling) {
            if (LOWORD(w) != ID_PAIR) g_sample = false;
            recalculate();
        }
        return 0;
    case WM_NOTIFY: {
        const NMHDR* n = (const NMHDR*)l;
        if (n->code == DTN_DATETIMECHANGE && !g_filling) {
            (n->idFrom == ID_TRADE ? g_ownTrade : g_ownQuoted) = true;
            recalculate();
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC: SetBkMode((HDC)w, TRANSPARENT); return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = {S(740), S(480)}; return 0;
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
        CW_USEDEFAULT, CW_USEDEFAULT, S(800), S(600), nullptr, nullptr, hi, nullptr);

    auto child = [&](DWORD ex, const wchar_t* cls, const wchar_t* txt, DWORD st, int id) {
        return CreateWindowExW(ex, cls, txt, WS_CHILD | WS_VISIBLE | st, 0, 0, 0, 0, g_main, (HMENU)(INT_PTR)id, hi, nullptr);
    };
    const wchar_t* label[] = {L"Currency pair", L"Spot", L"Trade date", L"Quote day (ON, TN)", L"Forward points: tenor, bid, offer"};
    for (int i = 0; i < 5; ++i) g_label[i] = child(0, L"STATIC", label[i], SS_NOPREFIX, ID_LABEL + i);
    g_pair = child(WS_EX_CLIENTEDGE, L"EDIT", L"usd/huf", WS_TABSTOP | ES_AUTOHSCROLL, ID_PAIR);
    g_spot = child(WS_EX_CLIENTEDGE, L"EDIT", L"343.93", WS_TABSTOP | ES_AUTOHSCROLL, ID_SPOT);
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
    recalculate();
    ShowWindow(g_main, cmd);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
        if (!IsDialogMessageW(g_main, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
