#pragma once

#include "Effect.h"
#include <cstdint>
#include <vector>

// Renders hanging icicles along the upper edge of the display with animated glints.
class Icicles : public Effect
{
public:
	Icicles(
		Adafruit_GFX &matrix,
		uint8_t max_length = 14,
		uint16_t ice_color = color565(80, 185, 255),
		uint8_t glint_speed = 6
	);

	void render() override;

private:
	struct Icicle {
		int16_t  x;
		uint8_t  half_w;
		uint8_t  len;
		uint16_t phase;
	};

	uint8_t             m_max_length;
	uint8_t             m_glint_speed;
	uint16_t            m_rim_color;
	uint16_t            m_body_color;
	uint16_t            m_shadow_color;
	uint16_t            m_highlight_color;
	uint32_t            m_tick{0};
	std::vector<Icicle> m_icicles;

	void initIcicles(int16_t w);
};
