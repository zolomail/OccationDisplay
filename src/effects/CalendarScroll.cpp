#include "CalendarScroll.h"
#include "Calendar.h"
#include <ctime>

CalendarScroll::CalendarScroll(
	Adafruit_GFX &matrix,
	uint8_t horizon_days,
	int16_t y,
	int16_t dx,
	uint16_t color,
	uint8_t font
) :
	ScrollText(matrix, "Calendar loading...", y, dx, color, font),
	m_horizon_days(horizon_days)
{
}

void CalendarScroll::render()
{
	const uint32_t now_ms = millis();
	const uint32_t ver    = Calendar::version();
	if (ver != m_last_version || (now_ms - m_last_check_ms >= 5000UL)) {
		m_last_version  = ver;
		m_last_check_ms = now_ms;

		const time_t now = time(nullptr);
		tm now_tm = {};
		localtime_r(&now, &now_tm);
		const String next = Calendar::formatTicker(m_horizon_days, now_tm);
		if (next != m_raw_text) {
			m_raw_text = next;
			String padded = next;
			const int pad_spaces = std::max<int>(16, m_matrix.width() / 4);
			padded.reserve(next.length() + pad_spaces);
			for (int i = 0; i < pad_spaces; ++i) {
				padded += ' ';
			}
			setText(padded);
		}
	}

	ScrollText::render();
}
