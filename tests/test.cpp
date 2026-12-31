// Tests of the calculation: g++ -std=c++17 -Iinclude tests/test.cpp && ./a.out
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include "report.h"
using namespace carry;

static int n(int ymd) { return toDays(ymd / 10000, ymd / 100 % 100, ymd % 100); }

// Days taken from the official lists and known value dates.
static void calendars() {
    struct { const char* ccy; std::vector<int> closed, open; } days[] = {
        {"usd", {20260619, 20261126, 20270118, 20270705, 20271011}, {20260703, 20270618, 20271224, 20271231, 20260403}},
        {"eur", {20260403, 20260406, 20260501, 20261225}, {20260514, 20260525, 20261224, 20261231}},
        {"jpy", {20260102, 20260506, 20260921, 20260922, 20260923, 20261231, 20270322, 20280103, 20280922}, {20260507, 20270104, 20280428}},
        {"gbp", {20260504, 20260525, 20260831, 20261228, 20271227, 20271228, 20280103}, {20261224, 20261229}},
        {"chf", {20260102, 20260514, 20260525, 20280801}, {20261224, 20261231, 20270803}},
        {"cad", {20260216, 20260518, 20260803, 20260930, 20261111, 20261228, 20280703, 20281002, 20281113}, {20260406, 20261229}},
        {"aud", {20260126, 20260427, 20260608, 20260803, 20261005, 20261228, 20270426}, {20260309, 20261103}},
        {"nzd", {20260102, 20260206, 20260427, 20260601, 20260710, 20261026, 20270208, 20270625}, {20260119, 20260126, 20270125, 20270201}},
        {"sek", {20260106, 20260514, 20260619, 20261224, 20261231, 20270625}, {20260525, 20260618}},
        {"nok", {20260402, 20260514, 20260525, 20261224, 20270517}, {20261231, 20260106}},
        {"huf", {20260102, 20260525, 20260820, 20260821, 20261023, 20261224, 20270315, 20271101}, {20260316, 20261231, 20271026}},
        {"pln", {20260106, 20260406, 20260604, 20261111, 20261224}, {20260403, 20260525, 20261231}},
        {"czk", {20260508, 20260706, 20260928, 20261028, 20261117, 20261224}, {20260707, 20261231}}};
    for (auto& c : days) {
        assert(exactCalendar(c.ccy));
        for (int d : c.closed) assert(!isBiz(c.ccy, n(d)));
        for (int d : c.open) assert(isBiz(c.ccy, n(d)));
    }
    assert(!exactCalendar("dkk") && !exactCalendar("sar") && !exactCalendar("try"));
    // Weekends: Friday-Saturday in Saudi Arabia, Saturday-Sunday in the Emirates (5 June 2026 is a Friday).
    assert(!isBiz("sar", n(20260605)) && !isBiz("sar", n(20260606)) && isBiz("sar", n(20260607)));
    assert(isBiz("aed", n(20260605)) && !isBiz("aed", n(20260606)) && !isBiz("aed", n(20260607)));

    struct { const char *base, *quote; int trade, spot; } spots[] = {
        {"cad", "chf", 20180803, 20180807}, {"usd", "sar", 20260603, 20260608}, {"usd", "sar", 20260604, 20260608},
        {"usd", "sar", 20260605, 20260609}, {"usd", "cad", 20261224, 20261229}, {"usd", "cad", 20260602, 20260603},
        {"usd", "jpy", 20270428, 20270506}, {"aud", "usd", 20260423, 20260428}, {"eur", "huf", 20260818, 20260824},
        {"eur", "usd", 20261125, 20261127}, {"usd", "mxn", 20261125, 20261130}, {"eur", "gbp", 20261124, 20261127}, {"usd", "uyu", 20271110, 20271115}};
    for (auto& s : spots) {
        assert(spotDate(n(s.trade), {s.base, s.quote}) == n(s.spot));
        assert(spotDate(n(s.trade), {s.quote, s.base}) == n(s.spot));
    }
    // ON and TN: from Wednesday over the long weekend; no ON on a Hungarian holiday; no TN if the next value date is spot;
    // for T+1 pairs TN starts on the spot date.
    struct { const char *base, *quote; int trade, on, tn; } shorts[] = {
        {"usd", "huf", 20261223, 5, 1}, {"usd", "huf", 20261224, 0, 1}, {"usd", "huf", 20260609, 1, 1}, {"usd", "huf", 20260611, 1, 3},
        {"usd", "huf", 20260612, 3, 1}, {"eur", "usd", 20261125, 2, 0}, {"eur", "usd", 20261009, 4, 0}, {"eur", "gbp", 20260430, 5, 0}, {"eur", "usd", 20261224, 4, 1},
        {"usd", "cad", 20261224, 5, 1}, {"usd", "cad", 20260609, 1, 1}, {"usd", "sar", 20260604, 4, 0}, {"usd", "sar", 20260602, 1, 1}};
    for (auto& s : shorts) {
        Pair q{s.base, s.quote};
        assert(overnightDays(q, n(s.trade)) == s.on && tomNextDays(q, n(s.trade)) == s.tn);
    }
    // Closed days up to spot: 24 HUF, 25 USD and HUF holiday, 26-27 weekend.
    auto cl = closedDays({"usd", "huf"}, n(20261223), n(20261229));
    assert(cl.size() == 3 && cl[0].from == n(20261224) && cl[0].holiday == std::vector<std::string>{"huf"} && cl[1].holiday.size() == 2);
    assert(cl[2].allWeekend && cl[2].from == n(20261226) && cl[2].to == n(20261227));
    cl = closedDays({"eur", "sar"}, n(20260604), n(20260608));  // Friday: SAR, Saturday: all, Sunday: EUR and USD
    assert(cl.size() == 3 && cl[0].weekend == std::vector<std::string>{"sar"} && cl[1].allWeekend && cl[2].weekend.size() == 2);
    assert(closedDays({"usd", "huf"}, n(20260609), n(20260611)).empty());
    // Day roll: New York 17:00 (22:00 UTC in winter, 21:00 in summer), PHP 10:00 UTC, NZD Wellington 7:00 (18:00 UTC in its summer, 19:00 in its winter).
    const Pair huf{"usd", "huf"}, nzd{"nzd", "usd"}, php{"usd", "php"};
    auto at = [](int ymd, int h, int m) { return n(ymd) * 86400LL + h * 3600 + m * 60; };
    assert(tradeDate(at(20261222, 21, 59), huf) == n(20261222) && tradeDate(at(20261222, 22, 0), huf) == n(20261223));
    assert(tradeDate(at(20260609, 20, 59), huf) == n(20260609) && tradeDate(at(20260609, 21, 0), huf) == n(20260610));
    assert(tradeDate(at(20260612, 23, 0), huf) == n(20260612) && tradeDate(at(20260614, 12, 0), huf) == n(20260612));
    assert(tradeDate(at(20261225, 12, 0), huf) == n(20261224));
    assert(tradeDate(at(20261221, 17, 59), nzd) == n(20261221) && tradeDate(at(20261221, 18, 0), nzd) == n(20261222));
    assert(tradeDate(at(20261217, 9, 59), php) == n(20261217) && tradeDate(at(20261217, 10, 0), php) == n(20261218));
    assert(tradeDate(at(20260609, 18, 59), nzd) == n(20260609) && tradeDate(at(20260609, 19, 0), nzd) == n(20260610));
}

// ON and TN points belong to the day they were quoted on.
static void quoteDays() {
    struct { int day, trade; } q[] = {{20261230, 20261230}, {20261025, 20261026}, {20261010, 20261009}, {20270101, 20261231}, {20270102, 20261231}, {20270103, 20270104}, {20261225, 20261224}};
    for (auto& c : q) assert(quoteTradeDay(n(c.day)) == n(c.trade));
    const Pair p{"usd", "huf"};
    const int wed = n(20261230), thu = n(20261231);
    int end;
    assert(tenorDays("ON", p, thu, end) == 4 && end == n(20270104) && tenorDays("TN", p, thu, end) == 1 && end == n(20270105));
    assert(tenorDays("ON", p, thu, end, wed) == 1 && end == thu && tenorDays("TN", p, thu, end, wed) == 4 && end == n(20270104));
    assert(tenorDays("SW", p, thu, end, wed) == 7 && end == n(20270112));  // every other tenor runs from the current spot date
    // The day rolls at 22:00 UTC in winter; for eight hours after that the older day is reported.
    auto at = [](int ymd, int h, int m) { return n(ymd) * 86400LL + h * 3600 + m * 60; };
    assert(!justRolledFrom(at(20261230, 21, 59), p) && justRolledFrom(at(20261230, 22, 0), p) == wed && justRolledFrom(at(20261231, 5, 59), p) == wed);
    assert(!justRolledFrom(at(20261231, 6, 0), p) && !justRolledFrom(at(20270102, 0, 0), p) && justRolledFrom(at(20270103, 23, 0), p) == thu);
}

static void quotes() {
    Quote q;
    for (auto s : {"ON:0.28:1.72", "on 0.28 1.72", "\tON\t0.28\t1.72\r", "USDHUF ON FWD 0.28 1.72 30/12", "ON;0.28;1.72", " ON | 0.28 | 1.72 "})
        assert(parseQuote(s, q) && q.tenor == "ON" && q.bid == 0.28 && q.offer == 1.72);
    assert(parseQuote("1y 309.0000 1,079.0000", q) && q.tenor == "1Y" && q.offer == 1079);
    assert(parseQuote("TN:-9.53:-4.31", q) && q.bid == -9.53);
    for (auto s : {"", "ON", "ON 1", "ON 2 1", "ON x 1", "0.28 1.72", "XX 1 2", "1Y6M 1 2", "ON 0,28 1,72", "1M:0,285:0,300", "1M 0,280 1,720", "1M 1,164 1,720",
                   "1Y 1 079.00 1 184.00", "1Y 1 184.00 1 300.00", "1Y 0.50 1 184.00", "1Y -1 184.00 -1 079.00", "1Y 1 184 1 300", "1Y -1 184.00 -950.00", "1Y 1 184.00 1300.00", "1Y -950 1 184.00",
                   "1Y 0.5 1 184", "1Y\t1 079.00\t1 184.00", "1Y\t950.00\t1 184.00"}) assert(!parseQuote(s, q));
    for (auto s : {"1Y 1 184", "1Y\t1\t184.00\t5\t300.00\t30/12", "1Y:1:184:200:300", "USDHUF 1Y FWD 1 184 30/12"}) assert(parseQuote(s, q) && q.bid == 1 && q.offer == 184);
    assert(parseQuote("1Y\t100\t140\t150\t160", q) && q.offer == 140 && parseQuote("1M\t99.5\t102\t100.75", q) && q.offer == 102);
}

static bool has(const Report& r, const char* s) {
    for (auto& x : r.notes) if (x.find(s) != std::string::npos) return true;
    return false;
}
static void reports() {
    Input in;
    in.pair = {"usd", "huf"}; in.spot = 340; in.trade = n(20261231);
    in.quotes = {{"ON", 0.5, 1.5}, {"TN", 2, 4}, {"1M", 20, 26}};
    Report r = makeReport(in);
    assert(r.spotDay == n(20270105) && r.rows.size() == 3 && r.rows[0].days == 4 && r.rows[1].days == 1 && r.rows[2].days == 31);
    assert(r.notes.size() == 1 && r.notes[0] == "Not business days: 1 Jan USD, HUF holiday; 2-3 Jan weekend.");
    in.rolledFrom = n(20261230);
    assert(has(makeReport(in), "ON, TN: the trade date has just rolled from 2026-12-30 Wed"));
    in.rolledFrom = 0; in.quoted = n(20261230);
    r = makeReport(in);
    assert(r.rows[0].days == 1 && r.rows[1].days == 4 && r.rows[2].days == 31 && has(r, "ON, TN: quoted on 2026-12-30 Wed"));
    assert(std::fabs(r.rows[1].mid - 3.0 / 100 / 340 * 360 / 4 * 100) < 1e-9);
    in.quotes = {{"1M", 20, 26}};
    assert(!has(makeReport(in), "quoted on"));
    in.pair = {"usd", "huf"}; in.trade = n(20261224); in.quoted = 0; in.quotes = {{"ON", 1, 2}};
    r = makeReport(in);
    assert(r.rows[0].days == 0 && r.rows[0].mid == 0 && has(r, "ON: no yield"));
    in.trade = n(20270101);  // no trading: the last trading day before counts, with and without the quote day
    for (int z : {0, n(20270101), n(20261231)}) { in.quoted = z; r = makeReport(in); assert(r.rows[0].days == 4 && has(r, "ON: quoted on 2026-12-31 Thu")); }
    in.quoted = 0;
    in.pair = {"eur", "usd"}; in.trade = n(20261125); in.quotes = {{"TN", 1, 2}};
    assert(has(makeReport(in), "TN: no separate trade"));
    in.pair = {"usd", "cad"}; in.trade = n(20260609);
    assert(has(makeReport(in), "TN: for a T+1 pair"));
    in.pair = {"usd", "brl"}; in.spot = 5; in.quotes = {{"1M", 1, 90000}};
    r = makeReport(in);
    assert(has(r, "scale of this pair is not verified") && has(r, "No holiday calendar for BRL") && !has(r, "checked for") && has(r, "Unrealistic yield"));
    in.pair = {"usd", "huf"}; in.trade = n(20280609); in.quotes = {{"1Y", 1, 2}};
    assert(has(makeReport(in), "checked for 2026-2028 only"));
    assert(closedText({"usd", "huf"}, n(20270129), n(20270202)) == "30-31 Jan weekend" && closedText({"usd", "huf"}, n(20261031), n(20261102)) == "31 Oct-1 Nov weekend");
}

int main() {
    Pair p;
    for (auto s : {"usd/huf", "USD-HUF", "usd huf", "usdhuf", " USD/HUF "}) assert(parsePair(s, p) && p.base == "usd" && p.quote == "huf");
    for (auto s : {"", "usd", "usd/hu1", "usd/usd", "usd/huff", "us?/huf"}) assert(!parsePair(s, p));
    parsePair("usd/huf", p);
    int t = toDays(2026, 12, 23);
    for (int z = 0; z < 60000; ++z) { Ymd d = fromDays(z); assert(toDays(d.y, d.m, d.d) == z); }
    auto len = [](const char* ten, int trade, const Pair& q) { int sp = spotDate(trade, q), e = tenorDate(ten, sp, q); return e ? e - sp : 0; };
    assert(spotDate(t, p) == toDays(2026, 12, 29));                              // 24 Hungarian, 25 common holiday
    assert(len("SW", t, p) == 7 && len("1M", t, p) == 31 && len("2W", t, p) == 14);
    assert(len("2M", t, p) == toDays(2027, 2, 26) - toDays(2026, 12, 29));       // the 28th is a Sunday, back to the 26th
    assert(len("1Y", t, p) == 365 && len("XX", t, p) == 0);
    calendars();
    quoteDays();
    quotes();
    reports();
    assert(std::fabs(yieldPct((85.12 + 184.88) / 2, 100, 343.93, 365) - 0.387145) < 1e-5); // 1.35 / 343.93 * 360 / 365
    assert(std::fabs(yieldPct((179644.17 + 186644.19) / 2, 10000, 51.4929, 365) - 35.0796) < 1e-3);
    int e = toDays(2027, 2, 24);                                                // spot: last business day of February
    assert(len("1M", e, p) == 33 && len("SW", e, p) == 7);
    assert(!len("1Y6M", t, p) && !len("M", t, p) && !len("", t, p));
    double v;
    assert(num("1,079.0000", v) && v == 1079 && num("-1,234,567.5", v) && v == -1234567.5);
    for (auto s : {"", "-", "?", "nan", "343,93", "0x10", "1,2,345", ",123", "1.2.3", "0,285", "-0,285", "1,164", "343,930", "0,285.5", "079.00", "-079", "1,234,567"}) assert(!num(s, v));
    assert(scaleFor({"usd", "czk"}).div == 1000 && scaleFor({"usd", "huf"}).known);
    assert(!scaleFor({"jpy", "huf"}).known && !scaleFor({"usd", "brl"}).known);
    int end;
    assert(tenorDays("ON", p, t, end) == 5 && end == toDays(2026, 12, 28));
    assert(tenorDays("TN", p, t, end) == 1 && end == toDays(2026, 12, 29));
    assert(tenorDays("1M", p, t, end) == 31 && end == toDays(2027, 1, 29) && tenorDays("XX", p, t, end) == 0);
    puts("OK");
}
