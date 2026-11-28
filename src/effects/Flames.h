#pragma once

#include <vector>
#include "Effect.h"

class Flames : public Effect
{
public:
	// max_decay: controls flame height (2 = tall full-screen flames, 5 = medium, 10 = low)
	// custom_palette: false = classic PSX/DOOM palette, true = gradient from flame_color -> white
	// flame_color: base RGB565 tint used when custom_palette is true
	// bg_color: background RGB565 color
	// wind_bias: horizontal wind (-2..+2)
	Flames(
		Adafruit_GFX &matrix,
		uint8_t max_decay = 3,
		bool custom_palette = false,
		uint16_t flame_color = color565(255, 90, 0),
		uint16_t bg_color = color565(0, 0, 0),
		int8_t wind_bias = 0
	);
	void render() override;

private:
	uint16_t              m_width;
	uint16_t              m_height;
	uint8_t               m_max_decay;
	int8_t                m_wind_bias;
	uint16_t              m_bg_color;
	uint32_t              m_rng_state;
	uint16_t              m_palette[37];
	std::vector<uint8_t>  m_heat;
	std::vector<uint16_t> m_fb;
};