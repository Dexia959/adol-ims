#define _POSIX_C_SOURCE 200809L
#include "sms_sysinfo.h"

#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

static unsigned long read_meminfo(const char *key)
{
    FILE *f = fopen("/proc/meminfo", "r");
    char line[128];
    unsigned long value = 0;
    if (!f) return 0;
    while (fgets(line, sizeof(line), f)) {
        size_t n = strlen(key);
        if (!strncmp(line, key, n) && line[n] == ':') {
            value = strtoul(line + n + 1, NULL, 10);
            break;
        }
    }
    fclose(f);
    return value;
}

static double read_uptime(void)
{
    FILE *f = fopen("/proc/uptime", "r");
    double value = 0;
    if (f) {
        if (fscanf(f, "%lf", &value) != 1) value = 0;
        fclose(f);
    }
    return value;
}

static void read_load(char *out, size_t capacity)
{
    FILE *f = fopen("/proc/loadavg", "r");
    out[0] = 0;
    if (!f) return;
    if (fscanf(f, "%15s", out) != 1) out[0] = 0;
    fclose(f);
}

static void fs_usage(const char *path, unsigned long *total_kb, unsigned long *free_kb)
{
    struct statvfs st;
    *total_kb = 0;
    *free_kb = 0;
    if (statvfs(path, &st)) return;
    *total_kb = (unsigned long)((double)st.f_blocks * st.f_frsize / 1024.0);
    *free_kb = (unsigned long)((double)st.f_bavail * st.f_frsize / 1024.0);
}

static void sms_db_path(char *out, size_t capacity)
{
    FILE *f;
    snprintf(out, capacity, "/etc_rw/sms.db");
    f = fopen("/mnt/userdata/smsims/smsims.conf", "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            if (!strncmp(line, "sms_db=", 7)) {
                char *v = line + 7;
                v[strcspn(v, "\r\n")] = 0;
                if (v[0] == '/') snprintf(out, capacity, "%s", v);
                break;
            }
        }
        fclose(f);
    }
}

void sms_sysinfo_json(char *json, size_t capacity)
{
    unsigned long mem_total = read_meminfo("MemTotal");
    unsigned long mem_free = read_meminfo("MemFree");
    unsigned long cached = read_meminfo("Cached");
    unsigned long buffers = read_meminfo("Buffers");
    unsigned long root_total, root_free, data_total, data_free;
    unsigned long db_bytes = 0;
    sqlite3_int64 sms_count = 0;
    char path[256], load[32];
    struct stat st;
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;

    fs_usage("/", &root_total, &root_free);
    fs_usage("/mnt/userdata", &data_total, &data_free);
    sms_db_path(path, sizeof(path));
    if (!stat(path, &st)) db_bytes = (unsigned long)st.st_size;
    if (sqlite3_open_v2(path, &db, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK) {
        if (sqlite3_prepare_v2(db, "select count(*) from sms", -1, &stmt, NULL) == SQLITE_OK &&
            sqlite3_step(stmt) == SQLITE_ROW)
            sms_count = sqlite3_column_int64(stmt, 0);
        if (stmt) sqlite3_finalize(stmt);
        sqlite3_close(db);
    }
    read_load(load, sizeof(load));
    snprintf(json, capacity,
             "{\"mem_total_kb\":%lu,\"mem_free_kb\":%lu,\"mem_avail_kb\":%lu,"
             "\"root_total_kb\":%lu,\"root_free_kb\":%lu,"
             "\"data_total_kb\":%lu,\"data_free_kb\":%lu,"
             "\"sms_db_bytes\":%lu,\"sms_count\":%lld,"
             "\"uptime_s\":%lu,\"load1\":\"%s\"}",
             mem_total, mem_free, mem_free + cached + buffers,
             root_total, root_free, data_total, data_free,
             db_bytes, (long long)sms_count,
             (unsigned long)read_uptime(), load);
}
