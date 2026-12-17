#pragma once
#include "scssdk.h"
// 0: solo startup, 1: content mounted, 2: managed session failed.
unsigned heavymp_content_initialize(scs_log_t log);
// Called at DLL attach; only schedules work outside the Windows loader lock.
void heavymp_content_early_attach();
// Short-lived dealer access, refreshed only from the connected server relay.
void heavymp_content_staff_access(bool allowed);
// HMN1 loopback packet: shows the message in the stock HUD (no effect while the HUD is unavailable).
void heavymp_content_notice(const unsigned char* data, unsigned size);
// Local SDK state for native keyboard filtering.
void heavymp_content_driving(float speed, bool driving);
