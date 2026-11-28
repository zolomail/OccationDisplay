#pragma once

#include <vector>
#include "Effect.h"

class WaveSim : public Effect
{
public:
	// drop_interval: frames between random raindrops (0 = disable random drops, 1 = every frame, etc.)
	// enable_boat:   enables a moving sine/cosine "speedboat" that carves continuous wakes
	// water_color:   base RGB565 tint for waves (troughs darken, crests brighten to white foam)
	// drop_strength: splash amplitude for raindrops (default 520)
	// boat_speed:    angular step per frame for the speedboat (default 0.045f)
	// damping:       energy loss per frame out of 32 (1 = long ripples, 8 = fast fade, default 1)
	WaveSim(
		Adafruit_GFX &matrix,
		uint16_t drop_interval = 5,
		bool enable_boat = true,
		uint16_t water_color = color565(0, 140, 255),
		int16_t drop_strength = 520,
		float boat_speed = 0.045f,
		uint8_t damping = 1
	);
	void render() override;

private:
	void addDrop(int16_t x, int16_t y, int16_t strength);

	uint16_t              m_width;
	uint16_t              m_height;
	uint16_t              m_stride;
	uint16_t              m_drop_interval;
	uint16_t              m_frame_count = 0;
	bool                  m_enable_boat;
	int16_t               m_drop_strength;
	float                 m_boat_speed;
	uint8_t               m_damping;
	float                 m_boat_phase  = 0.0f;
	uint32_t             m_rng_state;
	std::vector<int16_t>  m_buf_a;
	std::vector<int16_t>  m_buf_b;
	std::vector<uint16_t> m_fb;
	bool                  m_flip        = false;
	uint16_t             m_palette[256];
};
