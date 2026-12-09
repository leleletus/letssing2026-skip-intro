#pragma once

#include "lib.hpp"

/*
 * The mod's last log lines kept in memory, for a console where nothing reads svcOutputDebugString: the phone app or a PC
 * asks for them over the home network with "LSLINK1 LOG" (UDP 47810, duo.cpp).
 */
namespace modlog {
    void Add(const char *line, int n);                        // any thread
    int Lines(int first, char *out, int size, int *next);      // lines from number `first` on; returns bytes, *next = following line
}
