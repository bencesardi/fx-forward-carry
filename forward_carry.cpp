// Forward carry calculator: spot and forward points in, value dates and annualised yields out.
#include <cstdio>
#include <ctime>
#include <string>
#include "report.h"
using namespace carry;

static int fail(const std::string& m) { std::fprintf(stderr, "%s\n", m.c_str()); return 1; }

// Reads YYYY-MM-DD.
static bool parseDate(const char* s, int& z) {
    int y, m, d, n = 0;
    if (std::sscanf(s, "%4d-%2d-%2d%n", &y, &m, &d, &n) != 3 || s[n]) return false;
    z = toDays(y, m, d);
    Ymd back = fromDays(z);
    return back.y == y && back.m == m && back.d == d;
}

int main(int argc, char** argv) {
    if (argc < 4) return fail("Usage: forward_carry PAIR SPOT [--date YYYY-MM-DD] [--quoted YYYY-MM-DD] TENOR:BID:OFFER ...\n"
                              "       forward_carry usd/huf 343.93 --date 2026-12-23 1M:59.6:65.4 1Y:85.12:184.88\n"
                              "Tenors: ON, TN, SW, 1W ... 52W, 1M ... 12M, 1Y. BID and OFFER are forward points.\n"
                              "--date    trade date, default: the current one\n"
                              "--quoted  day of the ON and TN quotes, default: the trade date");
    Input in;
    if (!parsePair(argv[1], in.pair)) return fail(std::string("Not a currency pair: ") + argv[1]);
    if (!num(argv[2], in.spot) || in.spot <= 0) return fail(std::string("Not a spot rate: ") + argv[2] + " (use a decimal point, as in 343.93)");
    const long long now = (long long)std::time(nullptr);
    int bad = 0;
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--date" || a == "--quoted") {
            int z;
            if (++i >= argc || !parseDate(argv[i], z)) return fail(a + " needs a date: YYYY-MM-DD");
            if (a == "--quoted") { in.quoted = z; continue; }
            if (weekday(z) == SAT || weekday(z) == SUN) return fail("The trade date is on a weekend.");
            in.trade = z;
            continue;
        }
        Quote q;
        if (parseQuote(a, q)) in.quotes.push_back(q);
        else { std::fprintf(stderr, "Skipped, not TENOR:BID:OFFER with decimal points and BID <= OFFER: %s\n", a.c_str()); ++bad; }
    }
    if (in.quotes.empty()) return fail("No forward points to calculate with. Example: 1M:59.6:65.4");
    if (!in.trade) {
        in.trade = tradeDate(now, in.pair);
        if (!in.quoted) in.rolledFrom = justRolledFrom(now, in.pair);
    }
    const Report r = makeReport(in);
    std::printf("%s/%s   spot %g   points / %g\n", upper(in.pair.base).c_str(), upper(in.pair.quote).c_str(), in.spot, r.scale.div);
    std::printf("Trade date %s   Spot date %s\n\n%-6s %-15s %5s %9s %9s %9s\n", dateText(in.trade).c_str(), dateText(r.spotDay).c_str(),
                "Tenor", "Value date", "Days", "Bid %", "Offer %", "Mid %");
    for (const Row& x : r.rows)
        if (x.days) std::printf("%-6s %-15s %5d %9.2f %9.2f %9.2f\n", x.tenor.c_str(), dateText(x.end).c_str(), x.days, x.bid, x.offer, x.mid);
        else { std::printf("%-6s %-15s %5s %9s %9s %9s\n", x.tenor.c_str(), "-", "-", "-", "-", "-"); ++bad; }
    if (!r.notes.empty()) std::printf("\n");
    for (const std::string& n : r.notes) std::printf("%s\n", n.c_str());
    return bad ? 2 : 0;
}
