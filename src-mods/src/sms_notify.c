#include "sms_notify.h"

#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef SMSNOTIFY_PATH
#define SMSNOTIFY_PATH "/mnt/userdata/smsnotify.arm"
#endif

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* The vendor table stores Content as UTF-16BE hex; convert it back for JSON. */
static void utf16be_hex_to_utf8(const char *hex, char *out, size_t capacity)
{
    size_t i, n = strlen(hex), used = 0;
    unsigned int pending = 0;
    for (i = 0; i + 3 < n; i += 4) {
        int hi = hex_value(hex[i]), mid = hex_value(hex[i + 1]);
        int lo = hex_value(hex[i + 2]), end = hex_value(hex[i + 3]);
        unsigned int unit;
        if (hi < 0 || mid < 0 || lo < 0 || end < 0) break;
        unit = (unsigned int)((hi << 12) | (mid << 8) | (lo << 4) | end);
        if (unit >= 0xd800 && unit <= 0xdbff) { pending = unit; continue; }
        if (unit >= 0xdc00 && unit <= 0xdfff) {
            if (!pending) continue;
            unit = 0x10000 + ((pending - 0xd800) << 10) + (unit - 0xdc00);
            pending = 0;
        } else pending = 0;
        if (unit == 0) continue;
        if (unit < 0x80) {
            if (used + 1 < capacity) out[used++] = (char)unit;
        } else if (unit < 0x800) {
            if (used + 2 < capacity) {
                out[used++] = (char)(0xc0 | (unit >> 6));
                out[used++] = (char)(0x80 | (unit & 0x3f));
            }
        } else if (unit < 0x10000) {
            if (used + 3 < capacity) {
                out[used++] = (char)(0xe0 | (unit >> 12));
                out[used++] = (char)(0x80 | ((unit >> 6) & 0x3f));
                out[used++] = (char)(0x80 | (unit & 0x3f));
            }
        } else {
            if (used + 4 < capacity) {
                out[used++] = (char)(0xf0 | (unit >> 18));
                out[used++] = (char)(0x80 | ((unit >> 12) & 0x3f));
                out[used++] = (char)(0x80 | ((unit >> 6) & 0x3f));
                out[used++] = (char)(0x80 | (unit & 0x3f));
            }
        }
    }
    out[used] = 0;
}

void sms_notify_received(const char *sender, const char *utf16be_hex)
{
    char text[2048];
    pid_t pid;
    if (!sender || !sender[0] || !utf16be_hex || !utf16be_hex[0]) return;
    utf16be_hex_to_utf8(utf16be_hex, text, sizeof(text));
    if (!text[0]) return;
    pid = fork();
    if (pid < 0) return;
    if (pid == 0) {
        (void)setsid();
        execl(SMSNOTIFY_PATH, "smsnotify", "--sms", sender, text, (char *)NULL);
        _exit(127);
    }
    (void)waitpid(pid, NULL, 0);
}
