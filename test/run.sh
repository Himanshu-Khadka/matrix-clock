#!/bin/bash
# Runs the PC tests: needs only g++.
cd "$(dirname "$0")" && g++ -std=c++17 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Ifake -o /tmp/logic_test \
  logic_test.cpp ../MatrixClock/{app,api,canvas,display,json,schedule,settings,storage,synth,update,weather}.cpp && /tmp/logic_test
