#pragma once

#include "Effect.h"
#include <cstdint>
#include <vector>

// 3D starship-window warp-space / hyperspace effect with banking camera and motion trails.
class WarpSpace : public Effect
{
public:
	WarpSpace(
		Adafruit_GFX &matrix,
		uint8_t star_count = 130,
		uint8_t speed = 6,
		bool auto_warp = true,
		uint16_t warp_tint = color565(80, 190, 255)
	);

	void render() override;

private:
	struct Star {
		float    x;
		float    y;
		float    z;
		float    prev_z;
		uint16_t color;
	};

	uint8_t               m_speed;
	bool                  m_auto_warp;
	uint16_t              m_warp_tint;
	uint32_t              m_rng_state;
	float                 m_phase{0.0f};
	std::vector<Star>     m_stars;
	std::vector<uint16_t> m_fb;

	void respawnStar(Star &s, bool random_z);
	void drawStreak(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t col, int16_t w, int16_t h);
};
