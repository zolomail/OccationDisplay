#pragma once

#include "Effect.h"
#include <cstdint>
#include <vector>

// Shimmering Aurora Borealis ribbons over mountain silhouettes and a rippled lake reflection.
class Aurora : public Effect
{
public:
	Aurora(
		Adafruit_GFX &matrix,
		uint8_t palette = 0,
		uint8_t speed = 5
	);

	void render() override;

private:
	struct Star {
		uint16_t x;
		uint8_t  y;
		uint8_t  phase;
		uint8_t  speed;
		uint8_t  bright;
	};

	uint8_t               m_palette;
	uint8_t               m_speed;
	float                 m_phase{0.0f};
	std::vector<uint8_t>  m_mountain_y;
	std::vector<Star>     m_stars;
	std::vector<uint16_t> m_fb;

	void initScene(int w, int h);
};
