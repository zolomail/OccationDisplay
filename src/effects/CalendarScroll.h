#pragma once

#include "ScrollText.h"

// Scrolls upcoming Google Calendar events within a configurable day horizon.
// horizon_days = 0 uses the Web UI's configured horizon.
class CalendarScroll : public ScrollText
{
public:
	CalendarScroll(
		Adafruit_GFX &matrix,
		uint8_t horizon_days = 0,
		int16_t y = YPOS_CENTER,
		int16_t dx = -10,
		uint16_t color = 0xFFFF,
		uint8_t font = TINY_WIDE_FONT
	);

	void render() override;

private:
	uint8_t  m_horizon_days;
	uint32_t m_last_version{0};
	uint32_t m_last_check_ms{0};
	String   m_raw_text;
};
