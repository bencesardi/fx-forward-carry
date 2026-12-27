// FX dealing calendar: trade date, spot date and the value dates of the tenors.
//
// Full calendar (settlement holidays): USD EUR JPY GBP CHF CAD AUD NZD SEK NOK HUF PLN CZK.
// Every other currency: weekends only (Friday-Saturday where that is the weekend).
//
// Sources: LCH Recognised International Currency Holidays 2026/2027, ICE Currency Holidays 2027,
//   Fed, TARGET, SIX SIC, Norges Bank, RBA (CLS/RITS), AFMA 2026/06, NZFMA (NZBD), EBS Value Date Calendar.
// To be checked every year: one-off holidays and the Hungarian decree on working days (kLastYear, extraHoliday).
#pragma once
#include <algorithm>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

namespace carry {

struct Pair { std::string base, quote; };

static const int kFirstYear = 2026, kLastYear = 2028;  // the holidays were checked for these years

// ---------- Dates (day = days since 1970-01-01) ----------
struct Ymd { int y, m, d; };

inline int toDays(int y, int m, int d) {
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
inline Ymd fromDays(int z) {
    z += 719468;
    int era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
    int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int m = mp + (mp < 10 ? 3 : -9);
    return {yoe + era * 400 + (m <= 2), m, doy - (153 * mp + 2) / 5 + 1};
}
enum { SUN, MON, TUE, WED, THU, FRI, SAT };
inline int weekday(int z) { return (z % 7 + 11) % 7; }

inline int easterSunday(int y) {
    int a = y % 19, b = y / 100, c = y % 100, h = (19 * a + b - b / 4 - (b - (b + 8) / 25 + 1) / 3 + 15) % 30;
    int l = (32 + 2 * (b % 4) + 2 * (c / 4) - h - c % 4) % 7, m = (a + 11 * h + 22 * l) / 451;
    return toDays(y, (h + l - 7 * m + 114) / 31, (h + l - 7 * m + 114) % 31 + 1);
}

// ---------- Holidays ----------
// The day examined: called for weekdays only, so a holiday on a weekend needs no separate exclusion.
struct Day {
    int z, y, m, d, wd, easter;  // easter: distance from Easter Sunday
    explicit Day(int days) : z(days) {
        Ymd t = fromDays(z);
        y = t.y; m = t.m; d = t.d; wd = weekday(z); easter = z - easterSunday(y);
    }
    bool is(int mm, int dd) const { return m == mm && d == dd; }
    bool nth(int mm, int w, int n) const { return m == mm && wd == w && (d - 1) / 7 + 1 == n; }
    bool last(int mm, int w) const { return m == mm && wd == w && fromDays(z + 7).m != mm; }
    // A holiday on a weekend moves to the next Monday (sunOnly: from Sunday only).
    bool orMonday(int mm, int dd, bool sunOnly = false) const {
        int h = toDays(y, mm, dd), w = weekday(h);
        return z == h || (w == SUN && z == h + 1) || (!sunOnly && w == SAT && z == h + 2);
    }
    // Two consecutive holidays, both of them replaced (Christmas; New Year in New Zealand).
    bool pairOrNext(int mm, int dd) const {
        return is(mm, dd) || is(mm, dd + 1) || ((is(mm, dd + 2) || is(mm, dd + 3)) && (wd == MON || wd == TUE));
    }
    bool goodFriday() const { return easter == -2; }
    bool easterMonday() const { return easter == 1; }
    bool ascension() const { return easter == 39; }
    bool whitMonday() const { return easter == 50; }
};

inline bool japanBase(const Day& t) {
    int vernal = (int)(20.8431 + 0.242194 * (t.y - 1980)) - (t.y - 1980) / 4;
    int autumn = (int)(23.2488 + 0.242194 * (t.y - 1980)) - (t.y - 1980) / 4;
    return t.is(1, 1) || t.nth(1, MON, 2) || t.is(2, 11) || t.is(2, 23) || t.is(3, vernal) || t.is(4, 29) ||
           t.is(5, 3) || t.is(5, 4) || t.is(5, 5) || t.nth(7, MON, 3) || t.is(8, 11) || t.nth(9, MON, 3) ||
           t.is(9, autumn) || t.nth(10, MON, 2) || t.is(11, 3) || t.is(11, 23);
}
inline bool japanHoliday(const Day& t) {
    if (japanBase(t) || (t.m == 1 && t.d <= 3) || t.is(12, 31)) return true;
    for (int z = t.z - 1; japanBase(Day(z)); --z)  // a Sunday holiday is replaced on the first free day
        if (weekday(z) == SUN) return true;
    return japanBase(Day(t.z - 1)) && japanBase(Day(t.z + 1));  // a day between two holidays
}

inline bool matariki(int z) {  // dates fixed by law
    static const std::set<int> days{
        toDays(2025, 6, 20), toDays(2026, 7, 10), toDays(2027, 6, 25), toDays(2028, 7, 14), toDays(2029, 7, 6),
        toDays(2030, 6, 21), toDays(2031, 7, 11), toDays(2032, 7, 2), toDays(2033, 6, 24), toDays(2034, 7, 7),
        toDays(2035, 6, 29), toDays(2036, 7, 18), toDays(2037, 7, 10), toDays(2038, 6, 25), toDays(2039, 7, 15),
        toDays(2040, 7, 6)};
    return days.count(z) > 0;
}

// One-off days announced separately.
inline bool extraHoliday(const std::string& c, const Day& t) {
    if (c == "aud") return (t.y == 2026 && t.is(4, 27)) || (t.y == 2027 && t.is(4, 26));  // NSW, Anzac Day substitute
    if (c == "huf") return t.y == 2026 && (t.is(1, 2) || t.is(8, 21));                    // bridge days set by decree
    return false;
}

inline bool exactCalendar(const std::string& c) {
    static const std::set<std::string> known{"usd", "eur", "jpy", "gbp", "chf", "cad", "aud", "nzd", "sek", "nok", "huf", "pln", "czk"};
    return known.count(c) > 0;
}

inline bool isHoliday(const std::string& c, int z) {
    const Day t(z);
    const bool easter = t.goodFriday() || t.easterMonday();
    const bool xmas = t.is(12, 25) || t.is(12, 26);
    if (extraHoliday(c, t)) return true;
    if (c == "usd")  // Fed: a holiday on a Saturday is not replaced
        return t.orMonday(1, 1, true) || t.nth(1, MON, 3) || t.nth(2, MON, 3) || t.last(5, MON) || t.orMonday(6, 19, true) ||
               t.orMonday(7, 4, true) || t.nth(9, MON, 1) || t.nth(10, MON, 2) || t.orMonday(11, 11, true) ||
               t.nth(11, THU, 4) || t.orMonday(12, 25, true);
    if (c == "eur") return t.is(1, 1) || easter || t.is(5, 1) || xmas;
    if (c == "jpy") return japanHoliday(t);
    if (c == "gbp")
        return t.orMonday(1, 1) || easter || t.nth(5, MON, 1) || t.last(5, MON) || t.last(8, MON) || t.pairOrNext(12, 25);
    if (c == "chf")
        return t.is(1, 1) || t.is(1, 2) || easter || t.is(5, 1) || t.ascension() || t.whitMonday() || t.is(8, 1) || xmas;
    if (c == "cad")  // Toronto
        return t.orMonday(1, 1) || t.nth(2, MON, 3) || t.goodFriday() || (t.m == 5 && t.wd == MON && t.d >= 18 && t.d <= 24) ||
               t.orMonday(7, 1) || t.nth(8, MON, 1) || t.nth(9, MON, 1) || t.orMonday(9, 30) || t.nth(10, MON, 2) ||
               t.orMonday(11, 11) || t.pairOrNext(12, 25);
    if (c == "aud")  // Sydney
        return t.orMonday(1, 1) || t.orMonday(1, 26) || easter || t.is(4, 25) || t.nth(6, MON, 2) || t.nth(8, MON, 1) ||
               t.nth(10, MON, 1) || t.pairOrNext(12, 25);
    if (c == "nzd")  // NZBD: the Auckland and Wellington anniversaries are business days
        return t.pairOrNext(1, 1) || t.orMonday(2, 6) || easter || t.orMonday(4, 25) || t.nth(6, MON, 1) || matariki(z) ||
               t.nth(10, MON, 4) || t.pairOrNext(12, 25);
    if (c == "sek")
        return t.is(1, 1) || t.is(1, 6) || easter || t.is(5, 1) || t.ascension() || t.is(6, 6) ||
               (t.m == 6 && t.wd == FRI && t.d >= 19 && t.d <= 25) || t.is(12, 24) || xmas || t.is(12, 31);
    if (c == "nok")
        return t.is(1, 1) || t.easter == -3 || easter || t.is(5, 1) || t.is(5, 17) || t.ascension() || t.whitMonday() ||
               t.is(12, 24) || xmas;
    if (c == "huf")
        return t.is(1, 1) || t.is(3, 15) || easter || t.is(5, 1) || t.whitMonday() || t.is(8, 20) || t.is(10, 23) ||
               t.is(11, 1) || t.is(12, 24) || xmas;
    if (c == "pln")  // Good Friday is a business day
        return t.is(1, 1) || t.is(1, 6) || t.easterMonday() || t.is(5, 1) || t.is(5, 3) || t.easter == 60 || t.is(8, 15) ||
               t.is(11, 1) || t.is(11, 11) || t.is(12, 24) || xmas;
    if (c == "czk")
        return t.is(1, 1) || easter || t.is(5, 1) || t.is(5, 8) || t.is(7, 5) || t.is(7, 6) || t.is(9, 28) || t.is(10, 28) ||
               t.is(11, 17) || t.is(12, 24) || xmas;
    return false;
}

// ---------- Business days ----------
enum Weekend { SAT_SUN, FRI_SAT, FRI_ONLY };
inline Weekend weekendOf(const std::string& c) {
    // GCC: SAR, KWD, QAR, BHD, OMR Friday-Saturday (Sunday is a business day); AED Saturday-Sunday since 2022.
    static const std::set<std::string> friSat{"sar", "kwd", "qar", "bhd", "omr", "egp", "jod", "iqd", "dzd",
                                              "lyd", "syp", "yer", "sdg", "bdt", "afn", "mvr"};
    static const std::set<std::string> friOnly{"irr", "djf", "sos"};  // Saturday is a business day too
    return friSat.count(c) ? FRI_SAT : friOnly.count(c) ? FRI_ONLY : SAT_SUN;
}
inline bool isWeekend(const std::string& c, int z) {
    int w = weekday(z);
    switch (weekendOf(c)) {
    case FRI_SAT: return w == FRI || w == SAT;
    case FRI_ONLY: return w == FRI;
    default: return w == SAT || w == SUN;
    }
}
inline bool isBiz(const std::string& c, int z) { return !isWeekend(c, z) && !isHoliday(c, z); }
// A value date has to be a business day in both currencies and in USD (for crosses as well).
inline bool isValueDay(const Pair& p, int z) { return isBiz("usd", z) && isBiz(p.base, z) && isBiz(p.quote, z); }
inline int rollForward(const Pair& p, int z) { while (!isValueDay(p, z)) ++z; return z; }

// Closed days in [from, to) in the two currencies and in USD. Consecutive days of the same kind form one item.
struct Closed { int from, to; bool allWeekend; std::vector<std::string> weekend, holiday; };  // to: the last day
inline std::vector<Closed> closedDays(const Pair& p, int from, int to) {
    std::vector<std::string> ccys{p.base, p.quote};
    if (p.base != "usd" && p.quote != "usd") ccys.push_back("usd");
    std::vector<Closed> r;
    for (int z = from; z < to; ++z) {
        Closed d{z, z, false, {}, {}};
        for (const std::string& c : ccys)
            if (isWeekend(c, z)) d.weekend.push_back(c);
            else if (isHoliday(c, z)) d.holiday.push_back(c);
        if (d.weekend.empty() && d.holiday.empty()) continue;
        d.allWeekend = d.weekend.size() == ccys.size();
        if (!r.empty() && r.back().to == z - 1 && r.back().weekend == d.weekend && r.back().holiday == d.holiday) r.back().to = z;
        else r.push_back(d);
    }
    return r;
}

// ---------- Trade date ----------
// The day rolls at 17:00 New York time, at 7:00 Wellington time for NZD pairs and at 10:00 UTC for PHP pairs.
inline int tradeDate(long long utcSeconds, const Pair& p) {
    auto dayOf = [](long long s) { return (int)(s >= 0 ? s / 86400 : -((-s + 86399) / 86400)); };
    int y = fromDays(dayOf(utcSeconds)).y;
    auto sunday = [](int yy, int m, int from) { int z = toDays(yy, m, from); while (weekday(z) != SUN) ++z; return (long long)z * 86400; };
    int t;
    if (p.base == "nzd" || p.quote == "nzd") {
        // Daylight saving: last Sunday of September to first Sunday of April (change at 14:00 UTC on the day before).
        bool dst = utcSeconds < sunday(y, 4, 1) - 10 * 3600 || utcSeconds >= sunday(y, 9, 24) - 10 * 3600;
        t = dayOf(utcSeconds + (dst ? 13 : 12) * 3600 - 7 * 3600);
    } else if (p.base == "php" || p.quote == "php") {
        t = dayOf(utcSeconds + 14 * 3600);
    } else {
        // Daylight saving: second Sunday of March 7:00 UTC to first Sunday of November 6:00 UTC.
        bool dst = utcSeconds >= sunday(y, 3, 8) + 7 * 3600 && utcSeconds < sunday(y, 11, 1) + 6 * 3600;
        t = dayOf(utcSeconds - (dst ? 4 : 5) * 3600 + 7 * 3600);
    }
    // No trading on weekends, 1 January and 25 December: the last trading day counts.
    for (;; --t) {
        Ymd d = fromDays(t);
        int w = weekday(t);
        if (w != SAT && w != SUN && !(d.m == 1 && d.d == 1) && !(d.m == 12 && d.d == 25)) return t;
    }
}

// ---------- Spot date ----------
// Pairs with T+1 spot.
inline bool isT1Pair(const Pair& p) {
    static const std::set<std::string> lag1Pairs{"cadusd", "tryusd", "phpusd", "rubusd", "kztusd", "eurrub", "gbprub", "cnhrub", "jpyrub"};
    return lag1Pairs.count(std::min(p.base, p.quote) + std::max(p.base, p.quote)) > 0;
}
inline int spotDate(int trade, const Pair& p) {
    static const std::set<std::string> lag1Ccy{"cad", "try", "php", "rub"};
    static const std::set<std::string> latam{"mxn", "clp", "ars", "brl", "cop", "pen", "uyu", "pyg", "bob"};
    const bool t1 = isT1Pair(p);
    // A USD holiday on the day in between does not count, except for Latin American currencies.
    const bool strictUsd = latam.count(p.base) || latam.count(p.quote);
    int spot = trade;
    for (const std::string& c : {std::string("usd"), p.base, p.quote}) {
        int n = t1 || (c != "usd" && lag1Ccy.count(c)) ? 1 : 2, z = trade;
        while (n) {
            ++z;
            if (c == "usd" && !strictUsd ? weekday(z) != SAT && weekday(z) != SUN : isBiz(c, z)) --n;
        }
        spot = std::max(spot, z);
    }
    return rollForward(p, spot);
}

// ---------- Tenors ----------
inline int addMonths(const Pair& p, int spot, int n) {
    Ymd t = fromDays(spot);
    int k = t.y * 12 + t.m - 1 + n, y = k / 12, m = k % 12 + 1;
    int last = (m == 12 ? toDays(y + 1, 1, 1) : toDays(y, m + 1, 1)) - toDays(y, m, 1);
    bool eom = fromDays(rollForward(p, spot + 1)).m != t.m;  // from the last value date of a month to the last value date of a month
    int r = rollForward(p, toDays(y, m, eom ? last : std::min(t.d, last)));
    if (fromDays(r).m != m)  // modified following
        do --r; while (!isValueDay(p, r));
    return r;
}

// Length of the trades before spot, in calendar days. ON: from the trade date to the next value date,
// TN: from there to the value date after it. ON is 0 if the trade date is not a value date, because ON cannot settle then.
// TN is 0 if the next value date is already the spot date (for example a USD holiday on the day in between): ON then runs
// to spot and there is no separate TN trade. For T+1 pairs TN starts on the spot date, as is the convention.
inline int overnightDays(const Pair& p, int trade) { return isValueDay(p, trade) ? rollForward(p, trade + 1) - trade : 0; }
inline int tomNextDays(const Pair& p, int trade) {
    int tom = rollForward(p, trade + 1);
    if (!isT1Pair(p) && tom >= spotDate(trade, p)) return 0;
    return rollForward(p, tom + 1) - tom;
}

// The value date of a tenor; 0 if the tenor is unknown.
inline int tenorDate(const std::string& t, int spot, const Pair& p) {
    if (t.size() < 2 || t.size() > 4) return 0;
    if (t != "SW" && t.find_first_not_of("0123456789") != t.size() - 1) return 0;
    int n = t == "SW" ? 1 : std::atoi(t.c_str());
    if (n <= 0 || n > 600) return 0;
    switch (t.back()) {
    case 'W': return rollForward(p, spot + 7 * n);
    case 'M': return addMonths(p, spot, n);
    case 'Y': return addMonths(p, spot, 12 * n);
    }
    return 0;
}

}  // namespace carry
