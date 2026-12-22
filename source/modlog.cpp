#include "modlog.hpp"
#include "net.hpp"

#include <cstring>

namespace modlog {
namespace {
    constexpr int LINES = 96, WIDTH = 168;
    char s_lines[LINES][WIDTH];
    int s_count = 0;            // lines written so far (line k lives in s_lines[k % LINES])
    net::Lock s_lock;
}

void Add(const char *line, int n) {
    if (n <= 0) return;
    if (n > WIDTH - 2) n = WIDTH - 2;
    s_lock.lock();
    char *to = s_lines[s_count % LINES];
    std::memcpy(to, line, n);
    to[n] = 0;
    s_count++;
    s_lock.unlock();
}

int Lines(int first, char *out, int size, int *next) {
    int k = 0;
    s_lock.lock();
    if (first < s_count - LINES) first = s_count - LINES;
    if (first < 0) first = 0;
    int i = first;
    for (; i < s_count; i++) {
        const char *l = s_lines[i % LINES];
        int n = (int)std::strlen(l);
        if (k + n + 1 >= size) break;
        std::memcpy(out + k, l, n);
        out[k + n] = '\n';
        k += n + 1;
    }
    s_lock.unlock();
    *next = i;
    return k;
}

void First(const char *hook) {
    char line[80];
    int n = 0;
    for (const char *p = "[gancho] "; *p; p++) line[n++] = *p;
    for (const char *p = hook; *p && n < 78; p++) line[n++] = *p;
    svcOutputDebugString(line, n);
    Add(line, n);
}

}  // namespace modlog
