/* smsnotify: device-side SMS webhook push.
 *
 * The adol front end used to POST webhooks from the browser, which DingTalk,
 * WeCom, Feishu and WxPusher reject because their APIs have no CORS headers.
 * This helper reads /mnt/userdata/adol/sms_webhook.json and pushes from the
 * device itself over TLS, so the channel works with the page closed too.
 *
 * usage: smsnotify --test
 *        smsnotify --sms <number> <text>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "mbedtls/ssl.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/net_sockets.h"
#include "mbedtls/error.h"
#include "psa/crypto.h"

#define CONFIG_PATH "/mnt/userdata/adol/sms_webhook.json"
#define CFG_CAP 8192
#define BODY_CAP 16384
#define URL_CAP 2048
#define REQ_CAP 18432
#define RESP_CAP 4096

/* Kernel 3.4 has no getrandom(2); feed mbedtls from /dev/urandom instead. */
int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen)
{
    FILE *f;
    size_t n;
    (void)data;
    *olen = 0;
    f = fopen("/dev/urandom", "rb");
    if (!f) return -1;
    n = fread(output, 1, len, f);
    fclose(f);
    *olen = n;
    return n == len ? 0 : -1;
}

/* Copy a JSON string value (with simple unescaping) into out. */
static int cfg_str(const char *json, const char *key, char *out, size_t cap)
{
    char pattern[96];
    const char *p;
    size_t used = 0;
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    p = strstr(json, pattern);
    if (!p) { out[0] = 0; return 0; }
    p += strlen(pattern);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':') { out[0] = 0; return -1; }
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != '"') { out[0] = 0; return -1; }
    p++;
    while (*p && *p != '"') {
        char c = *p++;
        if (c == '\\' && *p) {
            char e = *p++;
            if (e == 'n') c = '\n';
            else if (e == 't') c = '\t';
            else if (e == 'r') c = '\r';
            else if (e == 'u') {
                unsigned int v = 0;
                int i, ok = 1;
                for (i = 0; i < 4; i++) {
                    char h = p[i];
                    if (h >= '0' && h <= '9') v = v * 16 + (unsigned)(h - '0');
                    else if (h >= 'a' && h <= 'f') v = v * 16 + (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') v = v * 16 + (unsigned)(h - 'A' + 10);
                    else { ok = 0; break; }
                }
                if (!ok) { c = '?'; }
                else {
                    p += 4;
                    if (v < 0x80) c = (char)v;
                    else if (v < 0x800) {
                        if (used + 2 < cap) {
                            out[used++] = (char)(0xc0 | (v >> 6));
                            out[used++] = (char)(0x80 | (v & 0x3f));
                        }
                        continue;
                    } else {
                        if (used + 3 < cap) {
                            out[used++] = (char)(0xe0 | (v >> 12));
                            out[used++] = (char)(0x80 | ((v >> 6) & 0x3f));
                            out[used++] = (char)(0x80 | (v & 0x3f));
                        }
                        continue;
                    }
                }
            }
        }
        if (used + 1 < cap) out[used++] = c;
    }
    out[used] = 0;
    return 0;
}

static int cfg_bool(const char *json, const char *key, int fallback)
{
    char pattern[96];
    const char *p;
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    p = strstr(json, pattern);
    if (!p) return fallback;
    p += strlen(pattern);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':') return fallback;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (!strncmp(p, "true", 4)) return 1;
    if (!strncmp(p, "false", 5)) return 0;
    return fallback;
}

static void json_escape(const char *src, char *dst, size_t cap)
{
    size_t used = 0;
    while (*src && used + 8 < cap) {
        unsigned char c = (unsigned char)*src++;
        switch (c) {
        case '"':  dst[used++] = '\\'; dst[used++] = '"'; break;
        case '\\': dst[used++] = '\\'; dst[used++] = '\\'; break;
        case '\n': dst[used++] = '\\'; dst[used++] = 'n'; break;
        case '\r': dst[used++] = '\\'; dst[used++] = 'r'; break;
        case '\t': dst[used++] = '\\'; dst[used++] = 't'; break;
        default:
            if (c < 0x20) { used += (size_t)snprintf(dst + used, cap - used, "\\u%04x", c); }
            else dst[used++] = (char)c;
        }
    }
    dst[used] = 0;
}

static int has_digit_run(const char *text, size_t min, size_t max, char *code, size_t cap)
{
    const char *p = text, *start;
    while (*p) {
        if (*p >= '0' && *p <= '9') {
            start = p;
            while (*p >= '0' && *p <= '9') p++;
            if ((size_t)(p - start) >= min && (size_t)(p - start) <= max) {
                size_t n = (size_t)(p - start);
                if (n >= cap) n = cap - 1;
                memcpy(code, start, n);
                code[n] = 0;
                return 1;
            }
        } else p++;
    }
    return 0;
}

static void find_code(const char *text, char *code, size_t cap)
{
    static const char *keys[] = {"验证码", "校验码", "动态码", "确认码", "随机码", "认证码"};
    const char *p;
    size_t i;
    code[0] = 0;
    for (i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        p = strstr(text, keys[i]);
        if (p) {
            int skip = 0;
            p += strlen(keys[i]);
            /* Skip separator bytes (ASCII or UTF-8) before the digits. */
            while (*p && !(*p >= '0' && *p <= '9') && skip < 8) { p++; skip++; }
            if (has_digit_run(p, 4, 8, code, cap) && code[0]) return;
        }
    }
    has_digit_run(text, 6, 6, code, cap);
}

struct http_result {
    int status;
    char body[RESP_CAP];
};

static int parse_url(const char *url, char *host, size_t host_cap, int *port,
                     char *path, size_t path_cap, int *tls)
{
    const char *p;
    size_t n;
    if (!strncmp(url, "https://", 8)) { *tls = 1; *port = 443; p = url + 8; }
    else if (!strncmp(url, "http://", 7)) { *tls = 0; *port = 80; p = url + 7; }
    else return -1;
    n = strcspn(p, "/:?");
    if (!n || n >= host_cap) return -1;
    memcpy(host, p, n);
    host[n] = 0;
    p += n;
    if (*p == ':') {
        *port = atoi(p + 1);
        p++;
        while (*p && *p != '/') p++;
    }
    if (!*p) snprintf(path, path_cap, "/");
    else snprintf(path, path_cap, "%s", p);
    return 0;
}

static int http_post(const char *url, const char *body, struct http_result *out)
{
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_net_context server;
    static const char *pers = "zxct-smsnotify";
    char host[256], path[1024], request[REQ_CAP], buffer[2048];
    char port[8], errbuf[128];
    int ret, tls, portnum, n, used = 0, failed = 0, ssl_ready = 0;
    char *split;

    if (parse_url(url, host, sizeof(host), &portnum, path, sizeof(path), &tls)) return -1;
    snprintf(port, sizeof(port), "%d", portnum);

    mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config_init(&conf);
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&drbg);
    mbedtls_net_init(&server);

    ret = 0;
    if ((ret = psa_crypto_init()) != PSA_SUCCESS) { failed = 1; goto fail; }
    if ((ret = mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy,
                                     (const unsigned char *)pers, strlen(pers))) != 0) { failed = 1; goto fail; }
    if ((ret = mbedtls_net_connect(&server, host, port,
                                   MBEDTLS_NET_PROTO_TCP)) != 0) { failed = 1; goto fail; }

    if (tls) {
        if ((ret = mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT,
                                               MBEDTLS_SSL_TRANSPORT_STREAM,
                                               MBEDTLS_SSL_PRESET_DEFAULT)) != 0) { failed = 1; goto fail; }
        mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_NONE);
        mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &drbg);
        if ((ret = mbedtls_ssl_setup(&ssl, &conf)) != 0) { failed = 1; goto fail; }
        if ((ret = mbedtls_ssl_set_hostname(&ssl, host)) != 0) { failed = 1; goto fail; }
        ssl_ready = 1;
        mbedtls_ssl_set_bio(&ssl, &server, mbedtls_net_send, mbedtls_net_recv, NULL);
        while ((ret = mbedtls_ssl_handshake(&ssl)) != 0) {
            if (ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE) { failed = 1; goto fail; }
        }
    }

    snprintf(request, sizeof(request),
             "POST %s HTTP/1.1\r\nHost: %s\r\nContent-Type: application/json\r\n"
             "Content-Length: %d\r\nConnection: close\r\n\r\n%s",
             path, host, (int)strlen(body), body);
    if (tls) {
        if ((ret = mbedtls_ssl_write(&ssl, (const unsigned char *)request,
                                     strlen(request))) < 0) { failed = 1; goto fail; }
        while ((n = mbedtls_ssl_read(&ssl, (unsigned char *)buffer + used,
                                     sizeof(buffer) - 1 - (size_t)used)) > 0) {
            used += n;
            if ((size_t)used >= sizeof(buffer) - 1) break;
        }
    } else {
        if ((ret = mbedtls_net_send(&server, (const unsigned char *)request,
                                    strlen(request))) < 0) { failed = 1; goto fail; }
        while ((n = mbedtls_net_recv(&server, (unsigned char *)buffer + used,
                                     sizeof(buffer) - 1 - (size_t)used)) > 0) {
            used += n;
            if ((size_t)used >= sizeof(buffer) - 1) break;
        }
    }
    buffer[used] = 0;
    ret = 0;
    out->status = atoi(strstr(buffer, " ") ? strstr(buffer, " ") + 1 : "0");
    split = strstr(buffer, "\r\n\r\n");
    if (split) {
        size_t len;
        split += 4;
        len = strlen(split);
        if (len >= sizeof(out->body)) len = sizeof(out->body) - 1;
        memcpy(out->body, split, len);
        out->body[len] = 0;
    } else {
        snprintf(out->body, sizeof(out->body), "%s", buffer);
    }
fail:
    if (failed) {
        mbedtls_strerror(ret, errbuf, sizeof(errbuf));
        snprintf(out->body, sizeof(out->body), "tls: -0x%04x %s", -ret, errbuf);
        out->status = 0;
    }
    if (ssl_ready) mbedtls_ssl_close_notify(&ssl);
    mbedtls_net_free(&server);
    mbedtls_ssl_free(&ssl);
    mbedtls_ssl_config_free(&conf);
    mbedtls_ctr_drbg_free(&drbg);
    mbedtls_entropy_free(&entropy);
    return failed ? -1 : 0;
}

static int body_has(const char *body, const char *needle)
{
    return body && strstr(body, needle) != NULL;
}

int main(int argc, char **argv)
{
    char config[CFG_CAP], channel[32], keyword[128] = "a豆", code[16] = "";
    char number[64] = "", text[4096] = "", title[512], content[4608];
    char esc_title[1024], esc_content[9216], esc_text[9216], esc_number[128];
    char url[URL_CAP], body[BODY_CAP];
    char bark[512], spt[256], app_token[256], uid[128], ntfy_topic[256], ntfy_server[256];
    char tg_token[256], tg_chat[128], feishu[512], wecom[128], custom[512], token[256];
    struct http_result result;
    int test = 0, enabled = 1, only_code = 0;
    FILE *f;
    size_t n;

    if (argc >= 2 && !strcmp(argv[1], "--test")) test = 1;
    else if (argc >= 4 && !strcmp(argv[1], "--sms")) {
        snprintf(number, sizeof(number), "%s", argv[2]);
        snprintf(text, sizeof(text), "%s", argv[3]);
    } else {
        fprintf(stderr, "usage: %s --test | --sms <number> <text>\n", argv[0]);
        return 2;
    }

    f = fopen(CONFIG_PATH, "rb");
    if (!f) { fprintf(stderr, "ERR: cannot read %s\n", CONFIG_PATH); return 1; }
    n = fread(config, 1, sizeof(config) - 1, f);
    fclose(f);
    config[n] = 0;

    cfg_str(config, "channel", channel, sizeof(channel));
    cfg_str(config, "keyword", keyword, sizeof(keyword));
    enabled = cfg_bool(config, "enabled", 0);
    only_code = cfg_bool(config, "onlyCode", 0);
    cfg_str(config, "barkUrl", bark, sizeof(bark));
    cfg_str(config, "wxpusherSpt", spt, sizeof(spt));
    cfg_str(config, "wxpusherAppToken", app_token, sizeof(app_token));
    cfg_str(config, "wxpusherUid", uid, sizeof(uid));
    cfg_str(config, "ntfyTopic", ntfy_topic, sizeof(ntfy_topic));
    cfg_str(config, "ntfyServer", ntfy_server, sizeof(ntfy_server));
    cfg_str(config, "tgBotToken", tg_token, sizeof(tg_token));
    cfg_str(config, "tgChatId", tg_chat, sizeof(tg_chat));
    cfg_str(config, "dingtalkToken", token, sizeof(token));
    cfg_str(config, "feishuUrl", feishu, sizeof(feishu));
    cfg_str(config, "wecomKey", wecom, sizeof(wecom));
    cfg_str(config, "customUrl", custom, sizeof(custom));

    if (test) {
        snprintf(number, sizeof(number), "10086");
        snprintf(text, sizeof(text),
                 "【测试通知】短信推送转发通道配置成功！验证码为 889922，请勿泄露。");
    } else {
        if (!enabled) { puts("SKIP: forwarding disabled"); return 0; }
        find_code(text, code, sizeof(code));
        if (only_code && !code[0]) { puts("SKIP: onlyCode set and no code found"); return 0; }
    }

    snprintf(title, sizeof(title), "【%s】%s", keyword, test ? "推送通道测试" : "收到新短信");
    snprintf(content, sizeof(content), "来自: %s\n内容: %s%s%s", number, text,
             code[0] ? "\n验证码: " : "", code);
    json_escape(text, esc_text, sizeof(esc_text));
    json_escape(number, esc_number, sizeof(esc_number));
    json_escape(title, esc_title, sizeof(esc_title));
    json_escape(content, esc_content, sizeof(esc_content));

    url[0] = 0;
    body[0] = 0;
    if (!strcmp(channel, "dingtalk")) {
        if (!token[0]) { puts("ERR: dingtalkToken 为空"); return 1; }
        snprintf(url, sizeof(url), "https://oapi.dingtalk.com/robot/send?access_token=%s", token);
        snprintf(body, sizeof(body),
                 "{\"msgtype\":\"text\",\"text\":{\"content\":\"%s\\n%s\"}}",
                 esc_title, esc_content);
    } else if (!strcmp(channel, "bark")) {
        if (!bark[0]) { puts("ERR: barkUrl 为空"); return 1; }
        if (!strncmp(bark, "http", 4)) snprintf(url, sizeof(url), "%s", bark);
        else snprintf(url, sizeof(url), "https://api.day.app/%s", bark);
        snprintf(body, sizeof(body),
                 "{\"title\":\"%s\",\"body\":\"%s\",\"group\":\"%s\"%s%s%s}",
                 esc_title, esc_content, keyword,
                 code[0] ? ",\"copy\":\"" : "", code[0] ? code : "", code[0] ? "\"" : "");
    } else if (!strcmp(channel, "ntfy")) {
        if (!ntfy_topic[0]) { puts("ERR: ntfyTopic 为空"); return 1; }
        snprintf(url, sizeof(url), "%s/", ntfy_server[0] ? ntfy_server : "https://ntfy.sh");
        snprintf(body, sizeof(body),
                 "{\"topic\":\"%s\",\"title\":\"%s\",\"message\":\"%s\",\"priority\":4}",
                 ntfy_topic, esc_title, esc_content);
    } else if (!strcmp(channel, "wxpusher")) {
        if (spt[0]) {
            snprintf(url, sizeof(url), "https://wxpusher.zjiecode.com/api/send/message/simple-push");
            snprintf(body, sizeof(body),
                     "{\"spt\":\"%s\",\"content\":\"%s\",\"summary\":\"%s\",\"contentType\":1}",
                     spt, esc_content, esc_title);
        } else if (app_token[0] && uid[0]) {
            snprintf(url, sizeof(url), "https://wxpusher.zjiecode.com/api/send/message");
            snprintf(body, sizeof(body),
                     "{\"appToken\":\"%s\",\"content\":\"%s\",\"summary\":\"%s\","
                     "\"contentType\":1,\"uids\":[\"%s\"]}",
                     app_token, esc_content, esc_title, uid);
        } else { puts("ERR: 请填写 WxPusher SPT 或 appToken+uid"); return 1; }
    } else if (!strcmp(channel, "telegram")) {
        if (!tg_token[0] || !tg_chat[0]) { puts("ERR: telegram token/chat 为空"); return 1; }
        snprintf(url, sizeof(url), "https://api.telegram.org/bot%s/sendMessage", tg_token);
        snprintf(body, sizeof(body),
                 "{\"chat_id\":\"%s\",\"text\":\"%s\\n\\n%s\",\"parse_mode\":\"Markdown\"}",
                 tg_chat, esc_title, esc_content);
    } else if (!strcmp(channel, "feishu")) {
        if (!feishu[0]) { puts("ERR: feishuUrl 为空"); return 1; }
        snprintf(url, sizeof(url), "%s", feishu);
        snprintf(body, sizeof(body),
                 "{\"msg_type\":\"text\",\"content\":{\"text\":\"%s\\n%s\"}}",
                 esc_title, esc_content);
    } else if (!strcmp(channel, "wecom")) {
        if (!wecom[0]) { puts("ERR: wecomKey 为空"); return 1; }
        snprintf(url, sizeof(url), "https://qyapi.weixin.qq.com/cgi-bin/webhook/send?key=%s", wecom);
        snprintf(body, sizeof(body),
                 "{\"msgtype\":\"text\",\"text\":{\"content\":\"%s\\n%s\"}}",
                 esc_title, esc_content);
    } else if (!strcmp(channel, "custom")) {
        if (!custom[0]) { puts("ERR: customUrl 为空"); return 1; }
        snprintf(url, sizeof(url), "%s", custom);
        snprintf(body, sizeof(body),
                 "{\"title\":\"%s\",\"from\":\"%s\",\"content\":\"%s\",\"code\":\"%s\"}",
                 esc_title, esc_number, esc_text, code);
    } else {
        printf("ERR: 未知推送渠道 [%s]\n", channel);
        return 1;
    }

    memset(&result, 0, sizeof(result));
    if (http_post(url, body, &result)) {
        printf("ERR: %s\n", result.body[0] ? result.body : "网络请求失败");
        return 1;
    }
    if (result.status < 200 || result.status >= 300) {
        printf("ERR: HTTP %d %.120s\n", result.status, result.body);
        return 1;
    }
    if (body_has(result.body, "\"errcode\":0") || body_has(result.body, "\"code\":1000") ||
        body_has(result.body, "\"code\":0") || body_has(result.body, "\"code\":200") ||
        body_has(result.body, "\"ok\":true") || result.body[0] == 0) {
        printf("OK: %s\n", channel);
        return 0;
    }
    if (strstr(result.body, "\"errcode\"") || strstr(result.body, "\"code\"") ||
        strstr(result.body, "\"ok\":false")) {
        printf("ERR: %s\n", result.body[0] ? result.body : "推送服务返回错误");
        return 1;
    }
    printf("OK: %s\n", channel);
    return 0;
}
