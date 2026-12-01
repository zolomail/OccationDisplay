#include "Calendar.h"

#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace {

constexpr char     PREFS_NS[]          = "calendar";
constexpr uint32_t REFRESH_INTERVAL_MS = 15UL * 60UL * 1000UL;

SemaphoreHandle_t          s_mutex = nullptr;
TaskHandle_t               s_task  = nullptr;
String                     s_url;
uint8_t                    s_horizon_days = 2;
String                     s_status       = "Not configured";
std::vector<CalendarEvent> s_events;
uint32_t                   s_version      = 1;

void ensureMutex()
{
	if (!s_mutex) {
		s_mutex = xSemaphoreCreateMutex();
	}
}

uint8_t clampHorizon(int v)
{
	if (v < 1) return 1;
	if (v > 14) return 14;
	return static_cast<uint8_t>(v);
}

// Minimal JSON array parser for [{"title":"...","start":123,"end":456,"allDay":false}, ...]
struct JsonCursor {
	const char* p;
	const char* end;

	void skipWs() {
		while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
	}
	bool consume(char ch) {
		skipWs();
		if (p < end && *p == ch) { ++p; return true; }
		return false;
	}
	bool parseString(String& out) {
		skipWs();
		if (p >= end || *p != '"') return false;
		++p;
		out = "";
		while (p < end && *p != '"') {
			if (*p == '\\' && p + 1 < end) {
				++p;
				if (*p == 'u' && p + 4 < end) {
					char hex[5] = { p[1], p[2], p[3], p[4], 0 };
					out += static_cast<char>(strtoul(hex, nullptr, 16) & 0xFF);
					p += 5;
				} else {
					out += *p++;
				}
			} else {
				out += *p++;
			}
		}
		if (p >= end || *p != '"') return false;
		++p;
		return true;
	}
	bool parseInt64(int64_t& out) {
		skipWs();
		if (p >= end) return false;
		char* endptr = nullptr;
		out = strtoll(p, &endptr, 10);
		if (endptr == p) return false;
		p = endptr;
		return true;
	}
	bool parseBool(bool& out) {
		skipWs();
		if (p + 4 <= end && strncmp(p, "true", 4) == 0) { p += 4; out = true; return true; }
		if (p + 5 <= end && strncmp(p, "false", 5) == 0) { p += 5; out = false; return true; }
		return false;
	}
	bool skipValue() {
		skipWs();
		if (p >= end) return false;
		if (*p == '"') { String tmp; return parseString(tmp); }
		if (*p == '{') {
			++p;
			if (consume('}')) return true;
			while (true) {
				String k;
				if (!parseString(k) || !consume(':') || !skipValue()) return false;
				if (consume(',')) continue;
				return consume('}');
			}
		}
		if (*p == '[') {
			++p;
			if (consume(']')) return true;
			while (true) {
				if (!skipValue()) return false;
				if (consume(',')) continue;
				return consume(']');
			}
		}
		while (p < end && *p != ',' && *p != '}' && *p != ']' && !isspace(static_cast<unsigned char>(*p))) {
			++p;
		}
		return true;
	}
};

bool parseEventsJson(const String& json, std::vector<CalendarEvent>& out)
{
	JsonCursor c{ json.c_str(), json.c_str() + json.length() };
	if (!c.consume('[')) return false;
	out.clear();
	if (c.consume(']')) return true;

	while (true) {
		if (!c.consume('{')) return false;
		CalendarEvent ev;
		if (!c.consume('}')) {
			while (true) {
				String key;
				if (!c.parseString(key) || !c.consume(':')) return false;
				if (key == "title") {
					if (!c.parseString(ev.title)) return false;
				} else if (key == "start") {
					int64_t v = 0;
					if (!c.parseInt64(v)) return false;
					ev.start = static_cast<time_t>(v);
				} else if (key == "end") {
					int64_t v = 0;
					if (!c.parseInt64(v)) return false;
					ev.end = static_cast<time_t>(v);
				} else if (key == "allDay") {
					bool b = false;
					if (!c.parseBool(b)) {
						int64_t v = 0;
						if (!c.parseInt64(v)) return false;
						b = (v != 0);
					}
					ev.all_day = b;
				} else {
					if (!c.skipValue()) return false;
				}
				if (c.consume(',')) continue;
				if (c.consume('}')) break;
				return false;
			}
		}
		if (ev.title.length() > 0 && out.size() < 40) {
			out.push_back(std::move(ev));
		}
		if (c.consume(',')) continue;
		if (c.consume(']')) break;
		return false;
	}

	std::sort(out.begin(), out.end(), [](const CalendarEvent& a, const CalendarEvent& b) {
		return a.start < b.start;
	});
	return true;
}

void fetchCalendarOnce()
{
	String url;
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	url = s_url;
	xSemaphoreGive(s_mutex);

	if (url.length() == 0) {
		xSemaphoreTake(s_mutex, portMAX_DELAY);
		s_events.clear();
		s_status = "Not configured";
		++s_version;
		xSemaphoreGive(s_mutex);
		return;
	}

	if (WiFi.status() != WL_CONNECTED) {
		xSemaphoreTake(s_mutex, portMAX_DELAY);
		s_status = "Waiting for Wi-Fi";
		++s_version;
		xSemaphoreGive(s_mutex);
		return;
	}

	WiFiClientSecure client;
	client.setInsecure();

	HTTPClient http;
	http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
	http.setTimeout(10000);

	if (!http.begin(client, url)) {
		xSemaphoreTake(s_mutex, portMAX_DELAY);
		s_status = "Invalid URL";
		++s_version;
		xSemaphoreGive(s_mutex);
		return;
	}

	const int code = http.GET();
	if (code == HTTP_CODE_OK) {
		const String body = http.getString();
		std::vector<CalendarEvent> parsed;
		if (parseEventsJson(body, parsed)) {
			xSemaphoreTake(s_mutex, portMAX_DELAY);
			s_events = std::move(parsed);
			s_status = "OK (" + String(s_events.size()) + " events)";
			++s_version;
			xSemaphoreGive(s_mutex);
		} else {
			xSemaphoreTake(s_mutex, portMAX_DELAY);
			s_status = "Invalid JSON response";
			++s_version;
			xSemaphoreGive(s_mutex);
		}
	} else {
		xSemaphoreTake(s_mutex, portMAX_DELAY);
		s_status = (code > 0) ? ("HTTP " + String(code)) : "Connection failed";
		++s_version;
		xSemaphoreGive(s_mutex);
	}
	http.end();
}

void calendarTask(void* /*arg*/)
{
	vTaskDelay(pdMS_TO_TICKS(3000));
	for (;;) {
		fetchCalendarOnce();
		ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(REFRESH_INTERVAL_MS));
	}
}

} // namespace

namespace Calendar {

void begin()
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	Preferences prefs;
	if (prefs.begin(PREFS_NS, true)) {
		s_url = prefs.getString("url", "");
		s_horizon_days = clampHorizon(prefs.getUChar("horizon", 2));
		prefs.end();
	}
	s_status = (s_url.length() > 0) ? "Fetching..." : "Not configured";
	xSemaphoreGive(s_mutex);

	if (!s_task) {
		xTaskCreatePinnedToCore(calendarTask, "calendar_task", 8192, nullptr, 1, &s_task, 0);
	}
}

void requestRefresh()
{
	if (s_task) {
		xTaskNotifyGive(s_task);
	}
}

String getUrl()
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	const String u = s_url;
	xSemaphoreGive(s_mutex);
	return u;
}

uint8_t getHorizonDays()
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	const uint8_t h = s_horizon_days;
	xSemaphoreGive(s_mutex);
	return h;
}

void setConfig(const String& url, uint8_t horizon_days)
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	s_url = url;
	s_url.trim();
	s_horizon_days = clampHorizon(horizon_days);
	Preferences prefs;
	if (prefs.begin(PREFS_NS, false)) {
		prefs.putString("url", s_url);
		prefs.putUChar("horizon", s_horizon_days);
		prefs.end();
	}
	s_status = (s_url.length() > 0) ? "Fetching..." : "Not configured";
	++s_version;
	xSemaphoreGive(s_mutex);
	requestRefresh();
}

String getStatus()
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	const String s = s_status;
	xSemaphoreGive(s_mutex);
	return s;
}

uint32_t version()
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	const uint32_t v = s_version;
	xSemaphoreGive(s_mutex);
	return v;
}

String formatTicker(uint8_t horizon_days, const tm& now_tm)
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	const uint8_t horizon = (horizon_days == 0) ? s_horizon_days : clampHorizon(horizon_days);
	const bool has_url = (s_url.length() > 0);
	const std::vector<CalendarEvent> events = s_events;
	xSemaphoreGive(s_mutex);

	if (!has_url) {
		return "Calendar not configured";
	}
	if (now_tm.tm_year < 120) {
		return "Waiting for time sync";
	}

	tm day_tm = now_tm;
	day_tm.tm_hour  = 0;
	day_tm.tm_min   = 0;
	day_tm.tm_sec   = 0;
	day_tm.tm_isdst = -1;
	const time_t today_start = mktime(&day_tm);
	const time_t now_epoch   = time(nullptr);
	const time_t horizon_end = today_start + static_cast<time_t>(horizon) * 86400;

	// Check whether events span beyond today so "Today: " is only shown when needed
	bool has_future_days = false;
	for (const CalendarEvent& ev : events) {
		if (ev.end < now_epoch || ev.start >= horizon_end) continue;
		if (ev.start >= today_start + 86400) {
			has_future_days = true;
			break;
		}
	}

	String out;
	out.reserve(256);
	int last_day = -999;
	for (const CalendarEvent& ev : events) {
		if (ev.end < now_epoch || ev.start >= horizon_end) {
			continue;
		}

		tm ev_tm = {};
		localtime_r(&ev.start, &ev_tm);
		tm ev_day = ev_tm;
		ev_day.tm_hour  = 0;
		ev_day.tm_min   = 0;
		ev_day.tm_sec   = 0;
		ev_day.tm_isdst = -1;
		const int day_diff = std::max(0, static_cast<int>((mktime(&ev_day) - today_start + 43200) / 86400));

		if (day_diff != last_day) {
			if (out.length() > 0) {
				out += " - ";
			}
			if (day_diff == 0) {
				if (has_future_days) out += "Today: ";
			} else if (day_diff == 1) {
				out += "Tomorrow: ";
			} else {
				out += "+" + String(day_diff) + "d: ";
			}
			last_day = day_diff;
		} else {
			out += " ";
		}

		if (!ev.all_day) {
			char tbuf[8];
			snprintf(tbuf, sizeof(tbuf), "%d:%02d ", ev_tm.tm_hour, ev_tm.tm_min);
			out += tbuf;
		}
		out += ev.title;
	}

	if (out.length() == 0) {
		return "No appointments";
	}
	return out;
}

} // namespace Calendar
