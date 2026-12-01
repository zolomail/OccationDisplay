#pragma once

#include "Effect.h"
#include <cstdint>
#include <vector>

// Real-time Comanche-style Voxel Space 3D heightmap terrain flyover.
class VoxelSpace : public Effect
{
public:
	VoxelSpace(
		Adafruit_GFX &matrix,
		uint8_t theme = 0,
		uint8_t fly_speed = 5
	);

	void render() override;

private:
	static constexpr int MAP_SIZE = 128;
	static constexpr int MAP_MASK = MAP_SIZE - 1;

	uint8_t               m_theme;
	uint8_t               m_fly_speed;
	float                 m_pos_x{64.0f};
	float                 m_pos_y{64.0f};
	float                 m_angle{0.0f};
	float                 m_time{0.0f};
	float                 m_cam_h{170.0f};

	std::vector<uint8_t>  m_height;
	std::vector<uint16_t> m_color;
	std::vector<uint16_t> m_fb;
	std::vector<int16_t>  m_ybuf;

	void initTerrain();
};
