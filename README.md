# FX forward carry calculator

Annualised carry from FX forward points, with the value dates worked out from real settlement calendars. Small C++17 headers, a command-line tool, a Windows program and tests. No dependencies.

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

Not business days: 24 Dec HUF holiday; 25 Dec USD, HUF holiday; 26-27 Dec weekend.
```

The points above are sample input, not market data.

The overnight line shows why the calendar matters. A trade on Wednesday 23 December runs for five days, over two Hungarian holidays and a weekend. Counted as one day, the same points would look like five times the yield.

## Windows program

![The Windows program with sample numbers](docs/windows.png)

[Download ForwardCarry-windows-x64.zip](https://github.com/bencesardi/fx-forward-carry/releases/latest/download/ForwardCarry-windows-x64.zip), unpack it and start `ForwardCarry.exe`. There is nothing to install. It needs 64-bit Windows 10 or 11.

The window opens with a sample line for every usual tenor from overnight to one year: ON, TN, 1W to 3W, 1M to 11M and 1Y. Type your own pair, spot rate and forward points over them, one line for each tenor, or paste the lines from a table. Lines you do not need can be deleted. The yields are recalculated after every change, and the window tells which lines still hold sample numbers. Write numbers with a decimal point: 0,285, 1,164 and 1 184.00 are not read, 1184 and 1,184.00 are. The program reads and writes no files and does not use the network.

The file has no digital signature, so Windows may show a warning at the first start. If you prefer, build it from the source.

## The quote day of ON and TN

The length of an overnight or tom-next trade belongs to the day its points were quoted on. After the day has rolled, points from the day before still cover the old period. Counted with the new day, the same points give a wrong yield.

Take points quoted on Wednesday 30 December 2026, with the yield calculated on Thursday:

| | ON | TN |
|---|---|---|
| Quoted on Wednesday 30 December | 1 day | 4 days, over 1 January and a weekend |
| Quoted on Thursday 31 December | 4 days | 1 day |

So the quote day can be set apart from the trade date: `--quoted` on the command line, *Quote day* in the window. If the day rolls while the window is open, the ON and TN points in it keep their day until you change them. Sources do not roll their points at the same moment. In the first eight hours after a roll the program says so if the difference changes the number of days.

```
$ ./forward_carry usd/huf 340 --date 2026-12-31 --quoted 2026-12-30 ON:0.5:1.5 TN:2:4 1M:20:26
```

## Formula

```
yield % = points / scale / spot × 360 / days × 100
```

This is the forward premium of the base currency, as simple interest on an actual/360 basis. The scale turns points into a price difference: 100 for HUF and JPY, 1,000 for CZK, 10,000 for most other quote currencies, 1 where the points are quoted outright. If the scale of a pair is not certain, the program says so.

## Dates

- **Trade date:** rolls at 17:00 New York time, at 7:00 Wellington time for NZD pairs and at 10:00 UTC for PHP pairs.
- **Spot:** T+2, or T+1 for the pairs that settle that way. A US holiday on the day in between does not count, except for Latin American currencies.
- **Value dates:** business days in both currencies and in USD. Weeks move to the next business day; months and the year are modified following, with the end-of-month rule.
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
sh windows/build.sh      # the Windows program, with MinGW-w64
```

Tenors: `ON`, `TN`, `SW`, `1W` to `52W`, `1M` to `12M`, `1Y`. Each one is given as `TENOR:BID:OFFER`, with decimal points. Without `--date` the program takes the current trade date, and without `--quoted` the ON and TN points count as quoted on the trade date.

## Limits

The programs have no market data and fetch none. Results depend on the points you enter. For information only, not investment advice.

## Licence

[MIT](LICENSE)
