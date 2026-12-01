#pragma once

#include "Effect.h"
#include "Weather.h"
#include "FlyingPng.h"
#include <cstdint>
#include <memory>

// Renders the 16x16 moon phase icon from LittleFS (/weather/moon_*.png).
class MoonCycle : public Effect
{
public:
	static constexpr int16_t ICON_WIDTH  = 16;
	static constexpr int16_t ICON_HEIGHT = 16;

	MoonCycle(
		Adafruit_GFX &matrix,
		int16_t x = 0,
		int16_t y = 0,
		int8_t phase_override = -1
	);

	void render() override;

	static const char* iconPath(uint8_t moon_phase);
	void renderAt(int16_t draw_x, int16_t draw_y);

private:
	int16_t m_x;
	int16_t m_y;
	int8_t  m_phase_override;

	std::unique_ptr<FlyingPng> m_cached_png;
	String                     m_cached_png_path;
	int16_t                    m_cached_x{-999};
	int16_t                    m_cached_y{-999};
};
