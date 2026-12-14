#ifndef SMS_SYSINFO_H
#define SMS_SYSINFO_H

#include <stddef.h>

/* Fill json with memory/flash/SMS-database usage for the web panel. */
void sms_sysinfo_json(char *json, size_t capacity);

#endif
