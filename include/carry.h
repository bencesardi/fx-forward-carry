// Forward carry: currency pair, scale of the forward points, tenor lengths, annualised yield. Value dates: calendar.h
#pragma once
#include <cctype>
#include <cstdlib>
#include <set>
#include <string>
#include "calendar.h"

namespace carry {

// ---------- Currency pair ----------
// Accepts: usd/huf, USD-HUF, usd huf, usdhuf
inline bool parsePair(const std::string& in, Pair& out) {
    std::string s;
    for (unsigned char c : in) {
        if (c < 128 && std::isalpha(c)) s += (char)std::tolower(c);
        else if (c != '/' && c != '-' && c != ' ') return false;
    }
    if (s.size() != 6 || s.substr(0, 3) == s.substr(3)) return false;
    out = {s.substr(0, 3), s.substr(3)};
    return true;
}

// ---------- Scale of the forward points, by quote currency ----------
// forward - spot = points / div
struct Scale { double div; bool known; };

inline Scale scaleFor(const Pair& p) {
    const std::string& q = p.quote;
    // With a low-value base currency the size of the points can differ, so the scale is reported as unknown.
    static const std::set<std::string> lowBase{"huf", "jpy", "krw", "idr", "inr", "clp", "cop", "vnd"};
    const bool ok = !lowBase.count(p.base);
    static const std::set<std::string> outright{"idr", "mxn", "twd", "php"};
    static const std::set<std::string> hundred{"huf", "jpy", "inr", "krw", "thb"};
    static const std::set<std::string> tenThousand{
        "usd", "eur", "gbp", "chf", "aud", "nzd", "cad", "pln", "try", "zar",
        "sek", "nok", "dkk", "ron", "ils", "sgd", "hkd"};
    if (outright.count(q)) return {1, ok};
    if (hundred.count(q)) return {100, ok};
    if (q == "czk") return {1000, ok};
    return {10000, ok && tenThousand.count(q) > 0};
}

// ---------- Numbers ----------
inline bool num(std::string s, double& v) {
    if (s.empty() || s.size() > 20 || s.find_first_not_of("0123456789.,+-") != std::string::npos) return false;
    // A comma can only separate thousands: exactly three digits have to follow it. Without a decimal point 1,164 could
    // be meant as 1.164, and 0,285 certainly is 0.285, so neither is read.
    if (s.find(',') != std::string::npos && (s.find('.') == std::string::npos || s.find('.') < s.rfind(','))) return false;
    const size_t first = s.find_first_not_of("+-");
    if (first != std::string::npos && s[first] == '0' && first + 1 < s.size() && s[first + 1] != '.') return false;  // 079, 0,285.5
    for (size_t i; (i = s.find(',')) != std::string::npos; s.erase(i, 1)) {
        size_t k = s.find_first_not_of("0123456789", i + 1);
        if (i == 0 || (k == std::string::npos ? s.size() : k) - i != 4) return false;
    }
    char* e; v = std::strtod(s.c_str(), &e);
    return *e == 0 && e != s.c_str();
}

// ---------- Yield ----------
// Annualised forward premium of the base currency in percent: simple interest, actual/360.
inline double yieldPct(double points, double div, double spot, int days) {
    return points / div / spot * 360.0 / days * 100.0;
}

// Trade date a quote belongs to: a Sunday quote already to Monday, a Saturday quote still to Friday,
// a quote from 1 January or 25 December to the last trading day before.
inline int quoteTradeDay(int z) {
    auto closed = [](int d) { Ymd t = fromDays(d); int w = weekday(d); return w == SAT || w == SUN || (t.m == 1 && t.d == 1) || (t.m == 12 && t.d == 25); };
    const int step = weekday(z) == SUN ? 1 : -1;
    while (closed(z)) z += step;
    return z;
}

// Calendar days of a tenor; 0 if it is unknown or cannot settle. The value date goes to 'end'.
// ON runs from the trade date, TN from the next value date, every other tenor from spot.
// ON and TN points belong to the day they were quoted on: after the day has rolled, the old points still cover the old
// period. 'quoted' is the trade date of the quote, 0 if it is the same as 'trade'.
inline int tenorDays(const std::string& tenor, const Pair& p, int trade, int& end, int quoted = 0) {
    const int from = quoted ? quoted : trade;
    if (tenor == "ON") { int d = overnightDays(p, from); end = from + d; return d; }
    if (tenor == "TN") { int d = tomNextDays(p, from); end = rollForward(p, from + 1) + d; return d; }
    const int spot = spotDate(trade, p);
    end = tenorDate(tenor, spot, p);
    return end ? end - spot : 0;
}

}  // namespace carry
