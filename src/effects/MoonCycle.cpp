#include "MoonCycle.h"

MoonCycle::MoonCycle(Adafruit_GFX &matrix, int16_t x, int16_t y, int8_t phase_override)
	: Effect(matrix), m_x(x), m_y(y), m_phase_override(phase_override)
{
}

const char* MoonCycle::iconPath(uint8_t moon_phase)
{
	static const char* const MOON_FILES[8] = {
		"/weather/moon_new.png",
		"/weather/moon_waxing_crescent.png",
		"/weather/moon_first_quarter.png",
		"/weather/moon_waxing_gibbous.png",
		"/weather/moon_full.png",
		"/weather/moon_waning_gibbous.png",
		"/weather/moon_last_quarter.png",
		"/weather/moon_waning_crescent.png"
	};
	return MOON_FILES[moon_phase & 7];
}

void MoonCycle::renderAt(int16_t draw_x, int16_t draw_y)
{
	const uint8_t phase = (m_phase_override >= 0)
		? static_cast<uint8_t>(m_phase_override)
		: Weather::moonPhase();
	const char* png_path = iconPath(phase);
	if (!png_path) return;

	if (!m_cached_png || m_cached_png_path != png_path || m_cached_x != draw_x || m_cached_y != draw_y) {
		m_cached_png = std::make_unique<FlyingPng>(m_matrix, png_path, draw_x, draw_y);
		m_cached_png_path = png_path;
		m_cached_x = draw_x;
		m_cached_y = draw_y;
	}

	if (m_cached_png && m_cached_png->isValid()) {
		m_cached_png->render();
	}
}

void MoonCycle::render()
{
	const int16_t draw_x = resolveX(m_x, ICON_WIDTH);
	const int16_t draw_y = resolveY(m_y, ICON_HEIGHT);
	renderAt(draw_x, draw_y);
}
