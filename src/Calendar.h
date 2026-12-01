#pragma once

#include <Arduino.h>
#include <ctime>
#include <vector>

struct CalendarEvent {
	time_t start{0};
	time_t end{0};
	bool   all_day{false};
	String title;
};

namespace Calendar {

void begin();
void requestRefresh();

String  getUrl();
uint8_t getHorizonDays();
void    setConfig(const String& url, uint8_t horizon_days);

String   getStatus();
uint32_t version();

// Formats upcoming events within horizon_days (1=today, 2=today+tomorrow, etc.)
// as "14:00 Dentist  -  15:00 Karate  -  +1d 9:00 Yoga".
// Pass horizon_days=0 to use the configured Web UI horizon.
String formatTicker(uint8_t horizon_days, const tm& now_tm);

} // namespace Calendar
