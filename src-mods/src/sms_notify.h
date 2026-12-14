#ifndef SMS_NOTIFY_H
#define SMS_NOTIFY_H

/* Push a completed inbound SMS to the device-side webhook helper. */
void sms_notify_received(const char *sender, const char *utf16be_hex);

#endif
