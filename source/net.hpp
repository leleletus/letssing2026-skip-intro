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
    enum class FcntlCommand : int {};
    int Fcntl(int fd, FcntlCommand cmd, ...);   // the one the game imports (nn::socket::FcntlCommand)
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

    /* connect() with a time limit: without internet the packets vanish and a plain connect waits a minute or two,
       deaf to a new room from the phone. F_GETFL 3, F_SETFL 4, POLLOUT 4. Non-blocking is 4 in FreeBSD's numbering and
       0x800 in Linux's (nn::socket's newer API): both bits are set, the other one means nothing for F_SETFL. */
    inline int ConnectTimeout(int fd, const void *address, unsigned int length, int timeout_ms) {
        using C = nn::socket::FcntlCommand;
        int flags = nn::socket::Fcntl(fd, C(3));
        if (flags < 0) return nn::socket::Connect(fd, reinterpret_cast<const ::sockaddr *>(address), length);
        nn::socket::Fcntl(fd, C(4), flags | 4 | 0x800);
        int rc = nn::socket::Connect(fd, reinterpret_cast<const ::sockaddr *>(address), length);
        if (rc < 0) {
            PollFd pf = { fd, 4, 0 };
            int n = nn::socket::Poll(reinterpret_cast<::pollfd *>(&pf), 1, timeout_ms);
            rc = (n > 0 && (pf.revents & 4) && !(pf.revents & (8 | 16))) ? 0 : -1;   // POLLERR 8, POLLHUP 16
        }
        nn::socket::Fcntl(fd, C(4), flags);
        return rc;
    }

    inline long long NowMs() {
        u64 tick;
        asm volatile("mrs %0, cntpct_el0" : "=r"(tick));
        return (long long)(tick / 19200);   // the system counter runs at 19.2 MHz
    }
}
