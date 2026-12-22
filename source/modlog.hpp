#pragma once

#include "lib.hpp"

/*
 * The mod's last log lines kept in memory, for a console where nothing reads svcOutputDebugString: the phone app or a PC
 * asks for them over the home network with "LSLINK1 LOG" (UDP 47810, duo.cpp).
 */
namespace modlog {
    void Add(const char *line, int n);                        // any thread
    int Lines(int first, char *out, int size, int *next);      // lines from number `first` on; returns bytes, *next = following line
    void First(const char *hook);                              // "[gancho] <hook>": the first call of each hook, once
}

// In each hook's Callback: logs its first call (where a new host stops, the last of these lines says which hook ran last)
#define LS_FIRST(name) do { static bool ls_first_done_; if (!ls_first_done_) { ls_first_done_ = true; modlog::First(name); } } while (0)
