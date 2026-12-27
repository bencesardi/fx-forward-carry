// Forward carry: currency pair, scale of the forward points, annualised yield. Value dates: calendar.h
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
    // A comma can only separate thousands: exactly three digits have to follow it.
    if (s.find('.') < s.rfind(',') && s.find(',') != std::string::npos) return false;  // 1.234,567: not the English format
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

// Calendar days of a tenor; 0 if it is unknown or cannot settle. The value date goes to 'end'.
// ON runs from the trade date, TN from the next value date, every other tenor from spot.
inline int tenorDays(const std::string& tenor, const Pair& p, int trade, int& end) {
    if (tenor == "ON") { int d = overnightDays(p, trade); end = trade + d; return d; }
    if (tenor == "TN") { int d = tomNextDays(p, trade); end = rollForward(p, trade + 1) + d; return d; }
    const int spot = spotDate(trade, p);
    end = tenorDate(tenor, spot, p);
    return end ? end - spot : 0;
}

}  // namespace carry
