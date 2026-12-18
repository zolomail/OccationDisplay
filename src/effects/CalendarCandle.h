#pragma once

#include "Effect.h"
#include <cstdint>
#include <ctime>
#include <vector>

// Sideways Scandinavian-style 24-day Christmas Calendar Candle (Kalenderlys)
// with pine-and-berry base decoration, day markings 1..24, natural burn-down,
// subsurface wax glow, and an animated flickering flame.
class CalendarCandle : public Effect
{
public:
	CalendarCandle(
		Adafruit_GFX &matrix,
		const struct tm &time,
		uint16_t candle_color = color565(250, 240, 210),
		uint8_t preview_day = 0,
		uint8_t flame_speed = 5
	);
	~CalendarCandle() override = default;

	void render() override;

private:
	const struct tm      &m_time;
	uint16_t              m_candle_color;
	uint8_t               m_preview_day;
	uint8_t               m_flame_speed;
	float                 m_phase{0.0f};
	std::vector<uint16_t> m_fb;

	float computeBurnedDays() const;
	void drawPineCluster(int cx, int cy, float rx, float ry, uint8_t seed, int w, int h);
	void drawBauble(int bx, int by, int r, uint16_t base_col, int w, int h);
	void drawHolder(int holder_x, int cy, int candle_r, int w, int h);
	void drawCandleBody(int base_x, int tip_x, int full_tip_x, int cy, int candle_r, float tip_frac, int w, int h);
	void drawFlame(int wick_x, int cy, int w, int h);
};
