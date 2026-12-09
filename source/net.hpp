#pragma once

#include "lib.hpp"
#include <atomic>

/* The SDK's BSD sockets (the game links them for its online features), with the Switch's (FreeBSD) layouts. */
struct sockaddr;
struct in_addr;
struct pollfd;
namespace nn::socket {
    int Socket(int domain, int type, int protocol);
    int Connect(int fd, const ::sockaddr *address, unsigned int length);
    long Send(int fd, const void *buffer, unsigned long length, int flags);
    long Recv(int fd, void *buffer, unsigned long length, int flags);
    int Close(int fd);
    int InetAton(const char *text, ::in_addr *out);
    int Poll(::pollfd *fds, unsigned long count, int timeout_ms);
    int GetLastError();
    int Bind(int fd, const ::sockaddr *address, unsigned int length);
    long RecvFrom(int fd, void *buffer, unsigned long length, int flags, ::sockaddr *from, unsigned int *from_length);
    long SendTo(int fd, const void *buffer, unsigned long length, int flags, const ::sockaddr *to, unsigned int to_length);
}

namespace net {
    /* A lock shared by the game's threads and the mod's. Never a pure spinlock: the mod's threads run at a higher
       priority than the game's, and spinning on a lock that a lower-priority thread of the same core holds never lets
       that thread run (the console hung that way in the emulator, 2026-12-08). Nor nn::os::Mutex with exlaunch's
       MutexType: it hung as well (layout of this SDK). A busy lock sleeps 50 µs, which lets its holder run. */
    class Lock {
        std::atomic_flag flag = ATOMIC_FLAG_INIT;
    public:
        void lock() {
            while (flag.test_and_set(std::memory_order_acquire)) svcSleepThread(50000);
        }
        void unlock() { flag.clear(std::memory_order_release); }
    };

    struct SockAddrIn { u8 len; u8 family; u16 port; u32 addr; u8 zero[8]; };   // FreeBSD sockaddr_in
    struct PollFd { int fd; short events; short revents; };
    constexpr int AF_INET = 2, SOCK_STREAM = 1, SOCK_DGRAM = 2, POLLIN = 1;

    inline u16 Htons(int port) { return (u16)(((port >> 8) & 0xFF) | ((port & 0xFF) << 8)); }

    inline SockAddrIn Addr(u32 addr_be, int port) {
        return SockAddrIn{ sizeof(SockAddrIn), (u8)AF_INET, Htons(port), addr_be, {} };
    }

    inline long long NowMs() {
        u64 tick;
        asm volatile("mrs %0, cntpct_el0" : "=r"(tick));
        return (long long)(tick / 19200);   // the system counter runs at 19.2 MHz
    }
}
