#pragma once

#include "Effect.h"
#include "FlyingPng.h"
#include <cstdint>
#include <ctime>
#include <memory>
#include <vector>

// Sideways Scandinavian-style 24-day Christmas Calendar Candle (Kalenderlys)
// with a flat PNG evergreen base decoration, day markings 1..24, natural burn-down,
// daily wax buildup resetting at 02:00, subsurface wax glow, and an animated flame.
class CalendarCandle : public Effect
{
public:
	CalendarCandle(
		Adafruit_GFX &matrix,
		const struct tm &time,
		uint16_t candle_color = color565(250, 240, 210),
		int8_t preview_day = 0,
		uint8_t flame_speed = 5
	);
	~CalendarCandle() override = default;

	void render() override;

private:
	const struct tm           &m_time;
	uint16_t                   m_candle_color;
	int8_t                     m_preview_day;
	uint8_t                    m_flame_speed;
	float                      m_phase{0.0f};
	uint32_t                   m_demo_start_ms{0};
	std::vector<uint16_t>      m_fb;
	std::unique_ptr<FlyingPng> m_decor_png;
	bool                       m_decor_attempted{false};

	float computeBurnedDays() const;
	float computeDailyMelt() const;
	uint32_t currentDaySeed() const;
	void drawHolderFallback(int holder_x, int cy, int candle_r, int w, int h);
	void drawCandleBody(int base_x, int tip_x, int full_tip_x, int cy, int candle_r, int w, int h);
	void drawWaxBuildup(int base_x, int tip_x, int cy, int candle_r, float daily_melt, uint32_t day_seed, int w, int h);
	void drawFlame(int wick_x, int cy, int w, int h);
};
