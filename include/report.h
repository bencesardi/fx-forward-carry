// The table and the notes shown by both programs: forward_carry.cpp (command line) and windows/forward_carry_gui.cpp.
#pragma once
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "carry.h"

namespace carry {

struct Quote { std::string tenor; double bid, offer; };
struct Input {
    Pair pair; double spot = 0;
    int trade = 0;       // trade date
    int quoted = 0;      // day of the ON and TN quotes, 0 if it is the trade date
    int rolledFrom = 0;  // the trade date before, if the day has just rolled and nobody has named the quote day; else 0
    std::vector<Quote> quotes;
};
struct Row { std::string tenor; int end, days; double bid, offer, mid; };  // days = 0: no yield can be calculated
struct Report { Scale scale{1, true}; int spotDay = 0; std::vector<Row> rows; std::vector<std::string> notes; };

// ---------- Text ----------
inline std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
inline std::string dateText(int z) {
    static const char* const kDay[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    Ymd d = fromDays(z);
    char b[64]; std::snprintf(b, sizeof b, "%04d-%02d-%02d %s", d.y, d.m, d.d, kDay[weekday(z)]);
    return b;
}
inline std::string join(const std::vector<std::string>& v) {
    std::string s;
    for (const std::string& x : v) s += (s.empty() ? "" : ", ") + x;
    return s;
}

// The trade date before the current one if the day has rolled within the last eight hours, otherwise 0.
// Sources do not roll their ON and TN points at the same moment, so in these hours either period can be on the screen.
inline int justRolledFrom(long long utc, const Pair& p) {
    const int before = tradeDate(utc - 8 * 3600, p);
    return before != tradeDate(utc, p) ? before : 0;
}

// ---------- Input ----------
// One quote: a tenor, then bid and offer. Separators: space, tab, colon, semicolon or bar. Text before the tenor and
// after the offer is ignored, and so is the word FWD, so a row copied from a table can be read as well.
inline bool parseQuote(const std::string& line, Quote& q) {
    std::vector<std::string> w(1), sep(1);  // the words and what stands before each of them
    for (char c : line)
        if (std::string(" \t\r:;|").find(c) == std::string::npos) w.back() += c;
        else {
            if (!w.back().empty()) { w.emplace_back(); sep.emplace_back(); }
            sep.back() += c;
        }
    size_t i = 0;
    auto isTenor = [](const std::string& s) { return s == "ON" || s == "TN" || tenorDate(s, 0, {"usd", "eur"}) > 0; };
    while (i < w.size() && !isTenor(upper(w[i]))) ++i;
    if (i == w.size()) return false;
    q.tenor = upper(w[i++]);
    if (i < w.size() && upper(w[i]) == "FWD") ++i;
    // Thousands separated with a space, as in 1 184.00 1 300.00 or 950 1 184.00, would be cut into the wrong numbers.
    auto digits = [](const std::string& s, size_t from) { return std::min(s.find_first_not_of("0123456789", from), s.size()) - from; };
    auto group = [&](size_t k) {
        if (k + 1 >= w.size() || sep[k + 1] != " ") return false;
        const std::string &a = w[k], &b = w[k + 1];
        const size_t sign = a[0] == '-', n = digits(a, sign), m = digits(b, 0);
        return n >= 1 && n <= 3 && sign + n == a.size() && m == 3 && (b.size() == 3 || b[3] == '.');
    };
    double next;
    if (group(i + 1) || (group(i) && (group(i + 2) || (i + 2 < w.size() && sep[i + 2] == " " && num(w[i + 2], next))))) return false;
    return i + 1 < w.size() && num(w[i], q.bid) && num(w[i + 1], q.offer) && q.bid <= q.offer;
}

// ---------- Calculation ----------
inline std::string closedText(const Pair& p, int from, int to) {
    static const char* const kMonth[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    auto day = [](const Ymd& d, bool month) { return std::to_string(d.d) + (month ? std::string(" ") + kMonth[d.m - 1] : ""); };
    std::string s;
    for (const Closed& c : closedDays(p, from, to)) {
        const Ymd a = fromDays(c.from), z = fromDays(c.to);
        s += (s.empty() ? "" : "; ") + (c.to != c.from ? day(a, a.m != z.m) + "-" : "") + day(z, true);
        if (c.allWeekend) s += " weekend";
        else if (!c.weekend.empty()) s += " " + upper(join(c.weekend)) + " weekend";
        if (!c.holiday.empty()) s += (c.weekend.empty() ? " " : ", ") + upper(join(c.holiday)) + " holiday";
    }
    return s;
}

inline Report makeReport(const Input& in) {
    const Pair& p = in.pair;
    const int quoted = quoteTradeDay(in.quoted ? in.quoted : in.trade);
    Report r;
    r.scale = scaleFor(p);
    r.spotDay = spotDate(in.trade, p);
    int last = r.spotDay;
    std::vector<std::string> shortTenors, rolling, odd;
    bool tn = false, noOn = false, noTn = false;
    for (const Quote& q : in.quotes) {
        int end = 0;
        const int d = tenorDays(q.tenor, p, in.trade, end, quoted);
        auto y = [&](double pts) { return d ? yieldPct(pts, r.scale.div, in.spot, d) : 0; };
        r.rows.push_back({q.tenor, end, d, y(q.bid), y(q.offer), y((q.bid + q.offer) / 2)});
        last = std::max(last, end);
        if (r.rows.back().mid > 100 || r.rows.back().mid < -100) odd.push_back(q.tenor);
        if (q.tenor != "ON" && q.tenor != "TN") continue;
        shortTenors.push_back(q.tenor);
        if (in.rolledFrom && tenorDays(q.tenor, p, in.rolledFrom, end) != d) rolling.push_back(q.tenor);
        if (d && q.tenor == "TN") tn = true;
        if (!d) (q.tenor == "ON" ? noOn : noTn) = true;
    }
    auto& n = r.notes;
    const std::string closed = closedText(p, std::min(in.trade, quoted), r.spotDay);
    if (!closed.empty()) n.push_back("Not business days: " + closed + ".");
    if (!shortTenors.empty() && quoted != in.trade) n.push_back(join(shortTenors) + ": quoted on " + dateText(quoted) + ", the days are counted from that date.");
    if (!rolling.empty()) n.push_back(join(rolling) + ": the trade date has just rolled from " + dateText(in.rolledFrom) + ". If the points are from that day, set it as the quote day.");
    if (noOn) n.push_back("ON: no yield, the day of the quote is not a value date.");
    if (noTn) n.push_back("TN: no separate trade, the next value date is already the spot date.");
    if (tn && isT1Pair(p)) n.push_back("TN: for a T+1 pair it runs from the spot date to the next value date.");
    if (!r.scale.known) n.push_back("The scale of this pair is not verified. Check that one point is 1/" + std::to_string((int)r.scale.div) + ".");
    std::vector<std::string> rough;
    for (const std::string& c : {p.base, p.quote}) if (!exactCalendar(c)) rough.push_back(upper(c));
    if (!rough.empty()) n.push_back("No holiday calendar for " + join(rough) + ": only weekends are taken into account.");
    if (fromDays(std::min(in.trade, quoted)).y < kFirstYear || fromDays(last).y > kLastYear)
        n.push_back("The holidays were checked for " + std::to_string(kFirstYear) + "-" + std::to_string(kLastYear) + " only.");
    if (!odd.empty()) n.push_back("Unrealistic yield, check the points: " + join(odd) + ".");
    return r;
}

}  // namespace carry
