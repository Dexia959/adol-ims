#define _GNU_SOURCE
/* d623+ (M2FW1.0_RBC_ZY_HTTP_SL_V01.01.02P42U28_01) adapter.
 *
 * This firmware does not expose the vendor /goform/goform_set_cmd_process
 * endpoint on the goahead web server, and libatutils.so has no
 * send_app_req symbol for the internal IPC channel.  Both the ZWA backend
 * and the adol front end use the mWiFi at_cond relay instead:
 *
 *   GET http://127.0.0.1:2048/goform/goform_set_cmd_process
 *       ?goformId=EXECUTE_AT_COMMAND&at_cmd=<url-encoded AT command + CRLF>
 *   X-AT-Console: 1
 *
 * The relay answers HTTP 200 with the plain text modem reply ("OK",
 * "+CIMI: ...", "+CME ERROR: ...", ...).  No login is required.
 */
#include "at_http.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define AT_COND_PORT 2048
#define RAW_CAPACITY 8192

static char *form_encode(const char *s)
{
    static const char hex[] = "0123456789ABCDEF";
    char *out = malloc(strlen(s) * 3 + 1), *p = out;
    if (!out) return NULL;
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
            *p++ = (char)c;
        else { *p++ = '%'; *p++ = hex[c >> 4]; *p++ = hex[c & 15]; }
    }
    *p = 0;
    return out;
}

static int send_all(int fd, const char *data, size_t n)
{
    while (n) {
        ssize_t sent = send(fd, data, n, MSG_NOSIGNAL);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) return -1;
        data += sent; n -= (size_t)sent;
    }
    return 0;
}

static int command_ok(const char *result)
{
    const char *p = result;
    while ((p = strstr(p, "OK")) != NULL) {
        if ((p == result || p[-1] == '\r' || p[-1] == '\n') &&
            (!p[2] || p[2] == '\r' || p[2] == '\n')) return 1;
        p += 2;
    }
    return 0;
}

/* Run one AT command through at_cond; the reply body is copied into out. */
static int at_cond_call(const char *command, char *out, size_t capacity)
{
    struct sockaddr_in addr;
    struct timeval timeout = {15, 0};
    static char raw[RAW_CAPACITY];
    char *encoded, *body, *end;
    size_t used = 0, length;
    int fd, n, rc = -1;

    if (out && capacity) out[0] = 0;
    encoded = form_encode(command);
    if (!encoded) return -1;
    n = snprintf(raw, 1024,
        "GET /goform/goform_set_cmd_process?goformId=EXECUTE_AT_COMMAND&at_cmd=%s HTTP/1.0\r\n"
        "Host: 127.0.0.1:%d\r\n"
        "X-AT-Console: 1\r\n"
        "Connection: close\r\n\r\n",
        encoded, AT_COND_PORT);
    memset(encoded, 0, strlen(encoded));
    free(encoded);
    if (n < 0 || (size_t)n >= 1024) return -1;

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(AT_COND_PORT);
    if (inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) != 1) return -1;

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr))) goto out;
    if (send_all(fd, raw, (size_t)n)) goto out;
    while (used + 1 < sizeof(raw)) {
        ssize_t r = recv(fd, raw + used, sizeof(raw) - used - 1, 0);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        used += (size_t)r;
    }
    raw[used] = 0;
    if (strncmp(raw, "HTTP/1.", 7) || raw[9] != '2' || raw[10] != '0' || raw[11] != '0')
        goto out;
    end = strstr(raw, "\r\n\r\n");
    if (end) end += 4;
    else {
        end = strstr(raw, "\n\n");
        if (!end) goto out;
        end += 2;
    }
    body = end;
    length = strlen(body);
    while (length && (body[length - 1] == '\r' || body[length - 1] == '\n' ||
                      body[length - 1] == ' '))
        body[--length] = 0;
    if (out && capacity) {
        if (length >= capacity) length = capacity - 1;
        memcpy(out, body, length);
        out[length] = 0;
    }
    rc = 0;
out:
    close(fd);
    return rc;
}

static int call(struct at_http *client, const char *command,
                char *result, size_t size)
{
    client->failed = 0;
    client->last_ipc = 0;
    if (size) result[0] = 0;
    if (at_cond_call(command, result, size)) {
        /* Network layer failed: the channel itself is unavailable. */
        client->failed = 1;
        return -1;
    }
    return command_ok(result) ? 0 : -1;
}

int at_http_login(struct at_http *client, const char *password)
{
    char probe[64];
    (void)password;
    client->ipc_ready = 0;
    client->http_ready = 0;
    client->last_ipc = 0;
    client->failed = 0;
    client->web_pending = 0;
    memset(client->web_password, 0, sizeof(client->web_password));
    if (at_cond_call("AT", probe, sizeof(probe)) || !command_ok(probe)) {
        client->failed = 1;
        return -1;
    }
    client->http_ready = 1;
    return 0;
}

int at_http_web_login(struct at_http *client, const char *password)
{
    return at_http_login(client, password);
}

int at_http_command(struct at_http *client, const char *command,
                    char *result, size_t result_size)
{
    return call(client, command, result, result_size);
}

int at_http_command_once(struct at_http *client, const char *command,
                         char *result, size_t result_size)
{
    return call(client, command, result, result_size);
}

int at_http_command_web(struct at_http *client, const char *command,
                        char *result, size_t result_size)
{
    return call(client, command, result, result_size);
}

int at_http_command_alternate(struct at_http *client, const char *command,
                              char *result, size_t result_size)
{
    return call(client, command, result, result_size);
}

int at_http_command_on(struct at_http *client, enum at_transport transport,
                       const char *command, char *result, size_t result_size)
{
    (void)transport;
    return call(client, command, result, result_size);
}
