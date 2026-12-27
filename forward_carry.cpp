// Forward carry calculator: spot and forward points in, value dates and annualised yields out.
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include "carry.h"
using namespace carry;

static const char* const kDay[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static std::string text(int z) {
    Ymd d = fromDays(z);
    char b[64]; std::snprintf(b, sizeof b, "%04d-%02d-%02d %s", d.y, d.m, d.d, kDay[weekday(z)]);
    return b;
}
static std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
static int fail(const std::string& m) { std::fprintf(stderr, "%s\n", m.c_str()); return 1; }

int main(int argc, char** argv) {
    if (argc < 4) return fail("Usage: forward_carry PAIR SPOT [--date YYYY-MM-DD] TENOR:BID:OFFER ...\n"
                              "       forward_carry usd/huf 343.93 --date 2026-12-23 1M:59.6:65.4 1Y:85.12:184.88\n"
                              "Tenors: ON, TN, SW, 1W ... 52W, 1M ... 12M, 1Y. BID and OFFER are forward points.");
    Pair p; double spot;
    if (!parsePair(argv[1], p)) return fail(std::string("Not a currency pair: ") + argv[1]);
    if (!num(argv[2], spot) || spot <= 0) return fail(std::string("Not a spot rate: ") + argv[2]);
    int trade = tradeDate((long long)std::time(nullptr), p), i = 3;
    if (!std::strcmp(argv[i], "--date")) {
        int y, m, d, n = 0;
        if (i + 1 >= argc || std::sscanf(argv[i + 1], "%4d-%2d-%2d%n", &y, &m, &d, &n) != 3 || argv[i + 1][n]) return fail("--date needs YYYY-MM-DD");
        trade = toDays(y, m, d);
        Ymd back = fromDays(trade);
        if (back.y != y || back.m != m || back.d != d) return fail(std::string("No such date: ") + argv[i + 1]);
        if (weekday(trade) == SAT || weekday(trade) == SUN) return fail("The trade date is on a weekend.");
        i += 2;
    }
    const Scale scale = scaleFor(p);
    const int spotDay = spotDate(trade, p);
    std::printf("%s/%s   spot %g   points / %g%s\n", upper(p.base).c_str(), upper(p.quote).c_str(), spot, scale.div, scale.known ? "" : " (scale not verified)");
    std::printf("Trade date %s   Spot date %s\n\n%-6s %-15s %5s %9s %9s %9s\n", text(trade).c_str(), text(spotDay).c_str(), "Tenor", "Value date", "Days", "Bid %", "Offer %", "Mid %");
    int last = spotDay, bad = 0;
    for (; i < argc; ++i) {
        std::string a = argv[i]; size_t u = a.find(':'), w = u == std::string::npos ? u : a.find(':', u + 1);
        double b, o; int end = 0;
        std::string t = upper(a.substr(0, u));
        if (w == std::string::npos || !num(a.substr(u + 1, w - u - 1), b) || !num(a.substr(w + 1), o) || b > o) { std::fprintf(stderr, "Skipped, not TENOR:BID:OFFER with BID <= OFFER: %s\n", a.c_str()); ++bad; continue; }
        int days = tenorDays(t, p, trade, end);
        if (!days) { std::fprintf(stderr, "Skipped, %s cannot be calculated for this trade date\n", t.c_str()); ++bad; continue; }
        auto y = [&](double pts) { return yieldPct(pts, scale.div, spot, days); };
        std::printf("%-6s %-15s %5d %9.2f %9.2f %9.2f\n", t.c_str(), text(end).c_str(), days, y(b), y(o), y((b + o) / 2));
        if (end > last) last = end;
    }
    for (const std::string& c : {p.base, p.quote})
        if (!exactCalendar(c)) std::printf("\nNo holiday calendar for %s: only its weekends are taken into account.", upper(c).c_str());
    if (fromDays(trade).y < kFirstYear || fromDays(last).y > kLastYear) std::printf("\nThe holidays were checked for %d-%d only.", kFirstYear, kLastYear);
    std::printf("\n");
    return bad ? 2 : 0;
}
