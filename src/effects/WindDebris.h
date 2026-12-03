#pragma once

#include "Effect.h"
#include <cstdint>
#include <vector>

// Lightweight pixel debris flowing in wind gusts (leaves, dust, flecks).
class WindDebris : public Effect
{
public:
	WindDebris(
		Adafruit_GFX &matrix,
		uint8_t count = 35,
		uint8_t wind_speed = 5,
		uint8_t theme = 0
	);

	void render() override;

private:
	struct Particle {
		int32_t  x;     // Q8.8 fixed point
		int32_t  y;     // Q8.8 fixed point
		int16_t  vx;    // base horizontal speed (Q8.8)
		int16_t  vy;    // vertical drift (Q8.8)
		uint8_t  len;   // 1 or 2 px streak
		uint16_t color;
	};

	uint8_t               m_wind_speed;
	uint32_t              m_rng_state;
	float                 m_gust_phase{0.0f};
	std::vector<Particle> m_particles;
};
