#!/bin/sh
# Builds windows/ForwardCarry.exe with MinGW-w64: on Linux, or in w64devkit on Windows. Run it from any folder.
set -e
cd "$(dirname "$0")"
case "$(uname -s)" in Linux) P=x86_64-w64-mingw32-;; *) P=;; esac
${P}windres app.rc -o app.o
${P}g++ -std=c++17 -O2 -Wall -Wextra -fstack-protector-strong -s -municode -mwindows -static -Wl,--no-insert-timestamp -I../include \
    forward_carry_gui.cpp app.o -o ForwardCarry.exe -lcomctl32 -lgdi32
rm app.o
