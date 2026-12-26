#!/bin/bash
# Builds the PC version of the clock (libclock.so) from the same files the board uses.
cd "$(dirname "$0")"
g++ -std=c++17 -O1 -Wall -Wextra -fPIC -shared -I../MatrixClock -o "${1:-libclock.so}" sim.cpp \
  ../MatrixClock/{app,api,canvas,display,json,schedule,settings,synth,update,weather}.cpp
