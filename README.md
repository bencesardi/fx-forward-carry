# FX forward carry calculator

Annualised carry from FX forward points, with the value dates worked out from real settlement calendars. Small C++17 headers, a command-line tool and tests. No dependencies.

By [Bence Sardi](https://bencesardi.com) · ORCID [0009-0000-9424-1590](https://orcid.org/0009-0000-9424-1590)

## What it does

You type in the spot rate and the forward points of a currency pair. The program finds the trade date, the spot date and the value date of each tenor, counts the calendar days and gives the annualised yield on the bid, the offer and the mid.

```
$ ./forward_carry usd/huf 343.93 --date 2026-12-23 ON:0.28:1.72 TN:0.2:0.4 1M:59.6:65.4 1Y:85.12:184.88
USD/HUF   spot 343.93   points / 100
Trade date 2026-12-23 Wed   Spot date 2026-12-29 Tue

Tenor  Value date       Days     Bid %   Offer %     Mid %
ON     2026-12-28 Mon      5      0.06      0.36      0.21
TN     2026-12-29 Tue      1      0.21      0.42      0.31
1M     2027-01-29 Fri     31      2.01      2.21      2.11
1Y     2027-12-29 Wed    365      0.24      0.53      0.39
```

The points above are sample input, not market data.

The overnight line shows why the calendar matters. A trade on Wednesday 23 December runs for five days, over two Hungarian holidays and a weekend. Counted as one day, the same points would look like five times the yield.

## Formula

```
yield % = points / scale / spot × 360 / days × 100
```

This is the forward premium of the base currency, as simple interest on an actual/360 basis. The scale turns points into a price difference: 100 for HUF and JPY, 1,000 for CZK, 10,000 for most other quote currencies, 1 where the points are quoted outright. If the scale of a pair is not certain, the program says so.

## Dates

- **Trade date:** rolls at 17:00 New York time, at 7:00 Wellington time for NZD pairs and at 10:00 UTC for PHP pairs.
- **Spot:** T+2, or T+1 for the pairs that settle that way. A US holiday on the day in between does not count, except for Latin American currencies.
- **Value dates:** business days in both currencies and in USD, modified following, with the end-of-month rule.
- **ON and TN:** no overnight line if the trade date is not a value date, and no tom-next line if the next value date is already spot.

## Holiday calendars

| Coverage | Currencies |
|---|---|
| Settlement holidays, checked for 2026 to 2028 | USD, EUR, JPY, GBP, CHF, CAD, AUD, NZD, SEK, NOK, HUF, PLN, CZK |
| Weekends only | every other currency |

The sources are named at the top of [`include/calendar.h`](include/calendar.h). One-off holidays and the Hungarian decree on working days have to be checked every year.

## Build and test

```
g++ -std=c++17 -O2 -Iinclude forward_carry.cpp -o forward_carry
g++ -std=c++17 -Iinclude tests/test.cpp -o test && ./test
```

Tenors: `ON`, `TN`, `SW`, `1W` to `52W`, `1M` to `12M`, `1Y`. Each one is given as `TENOR:BID:OFFER`. Without `--date` the program takes the current trade date.

## Limits

The program has no market data and fetches none. Results depend on the points you enter. For information only, not investment advice.

## Licence

[MIT](LICENSE)
