#include "VoxelSpace.h"
#include "FastHub75.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr uint8_t BAYER4[4][4] = {
	{  0,  8,  2, 10 },
	{ 12,  4, 14,  6 },
	{  3, 11,  1,  9 },
	{ 15,  7, 13,  5 }
};

inline uint16_t ditherRgb565(int r, int g, int b, int x, int y)
{
	const int d = static_cast<int>(BAYER4[y & 3][x & 3]);
	const int dr = (d >> 1);
	const int dg = (d >> 2);
	const int rr = std::max(0, std::min(255, r + dr));
	const int gg = std::max(0, std::min(255, g + dg));
	const int bb = std::max(0, std::min(255, b + dr));
	return static_cast<uint16_t>(((rr & 0xF8) << 8) | ((gg & 0xFC) << 3) | (bb >> 3));
}

inline uint16_t lerpRgb565(uint16_t a, uint16_t b, uint8_t t)
{
	if (t == 0) return a;
	if (t == 255) return b;
	const uint16_t inv = 255 - t;
	uint8_t ar, ag, ab, br, bg, bb;
	unpackRgb565(a, ar, ag, ab);
	unpackRgb565(b, br, bg, bb);
	return color565(
		static_cast<uint8_t>((ar * inv + br * t) >> 8),
		static_cast<uint8_t>((ag * inv + bg * t) >> 8),
		static_cast<uint8_t>((ab * inv + bb * t) >> 8)
	);
}

inline uint16_t themeHorizon(uint8_t theme)
{
	switch (theme) {
		case 1:  return color565(90, 25, 10);  // Mars dusk
		case 2:  return color565(25, 65, 110); // Arctic sky
		default: return color565(95, 45, 25);  // Sunset alpine
	}
}

inline uint16_t themeSkyTop(uint8_t theme)
{
	switch (theme) {
		case 1:  return color565(18, 4, 4);
		case 2:  return color565(4, 12, 32);
		default: return color565(12, 16, 48);
	}
}

} // namespace

VoxelSpace::VoxelSpace(Adafruit_GFX &matrix, uint8_t theme, uint8_t fly_speed)
	: Effect(matrix),
	  m_theme(theme),
	  m_fly_speed(fly_speed < 1 ? 1 : fly_speed)
{
	initTerrain();
}

void VoxelSpace::initTerrain()
{
	constexpr int N = MAP_SIZE * MAP_SIZE;
	m_height.resize(N);
	m_color.resize(N);

	// Seamless multi-octave trigonometric heightfield (uses Arduino TWO_PI)
	for (int y = 0; y < MAP_SIZE; ++y) {
		const float fy = static_cast<float>(y) / static_cast<float>(MAP_SIZE);
		for (int x = 0; x < MAP_SIZE; ++x) {
			const float fx = static_cast<float>(x) / static_cast<float>(MAP_SIZE);
			float h = 0.0f;
			h += 0.50f * sinf(fx * TWO_PI * 2.0f) * cosf(fy * TWO_PI * 2.0f);
			h += 0.28f * sinf((fx * 3.0f + fy * 2.0f) * TWO_PI + 0.7f);
			h += 0.16f * cosf((fx * 5.0f - fy * 4.0f) * TWO_PI + 1.3f);
			h += 0.08f * sinf((fx * 9.0f + fy * 7.0f) * TWO_PI);

			const int hi = std::max(10, std::min(225, static_cast<int>((h * 0.52f + 0.5f) * 210.0f + 10.0f)));
			m_height[y * MAP_SIZE + x] = static_cast<uint8_t>(hi);
		}
	}

	// Slope-shaded terrain colors
	for (int y = 0; y < MAP_SIZE; ++y) {
		for (int x = 0; x < MAP_SIZE; ++x) {
			const int h = m_height[y * MAP_SIZE + x];
			const int hx = m_height[y * MAP_SIZE + ((x + 1) & MAP_MASK)];
			const int hy = m_height[((y + 1) & MAP_MASK) * MAP_SIZE + x];
			const int slope = (h - hx) + (h - hy);
			const uint8_t shade = static_cast<uint8_t>(std::max(70, std::min(255, 175 + slope * 5)));

			uint16_t base;
			if (m_theme == 1) { // Mars Canyon
				base = (h < 70) ? color565(130, 35, 15) :
				       (h < 155) ? color565(215, 85, 25) : color565(255, 155, 70);
			} else if (m_theme == 2) { // Arctic Ice
				base = (h < 75) ? color565(15, 55, 120) :
				       (h < 150) ? color565(70, 165, 225) : color565(225, 245, 255);
			} else { // Alpine Sunset
				base = (h < 68) ? color565(20, 65, 150) :
				       (h < 145) ? color565(35, 155, 55) :
				       (h < 195) ? color565(155, 125, 70) : color565(245, 245, 255);
			}
			m_color[y * MAP_SIZE + x] = scaleRgb565(base, shade);
		}
	}
}

void VoxelSpace::render()
{
	const int w = m_matrix.width();
	const int h = m_matrix.height();
	if (w <= 0 || h <= 0) return;

	if (static_cast<int>(m_fb.size()) != w * h) {
		m_fb.resize(static_cast<size_t>(w) * h);
		m_ybuf.resize(w);
	}

	// Fill dithered sky gradient
	const uint16_t sky_top = themeSkyTop(m_theme);
	const uint16_t sky_hor = themeHorizon(m_theme);
	uint8_t tr, tg, tb, hr, hg, hb;
	unpackRgb565(sky_top, tr, tg, tb);
	unpackRgb565(sky_hor, hr, hg, hb);
	const int hor_row = std::max(1, static_cast<int>(h * 0.48f));
	for (int y = 0; y < h; ++y) {
		const float t = std::min(1.0f, static_cast<float>(y) / static_cast<float>(hor_row));
		const int r = static_cast<int>(tr + (hr - tr) * t);
		const int g = static_cast<int>(tg + (hg - tg) * t);
		const int b = static_cast<int>(tb + (hb - tb) * t);
		uint16_t *row = m_fb.data() + static_cast<size_t>(y) * w;
		for (int x = 0; x < w; ++x) {
			row[x] = ditherRgb565(r, g, b, x, y);
		}
	}
	std::fill(m_ybuf.begin(), m_ybuf.end(), static_cast<int16_t>(h));

	// Smoothly steer & fly over the terrain
	m_time += 0.02f;
	m_angle += sinf(m_time * 0.45f) * 0.015f;
	const float speed = static_cast<float>(m_fly_speed) * 0.09f;
	const float cos_a = cosf(m_angle);
	const float sin_a = sinf(m_angle);
	m_pos_x += cos_a * speed;
	m_pos_y += sin_a * speed;

	// Sample ground under camera and slightly ahead so we never clip into front peaks
	uint8_t local_max = 0;
	for (int d = 0; d <= 16; d += 8) {
		const int sx = static_cast<int>(floorf(m_pos_x + cos_a * d)) & MAP_MASK;
		const int sy = static_cast<int>(floorf(m_pos_y + sin_a * d)) & MAP_MASK;
		local_max = std::max(local_max, m_height[sy * MAP_SIZE + sx]);
	}
	const float target_cam_h = std::max(static_cast<float>(local_max) + 46.0f, 165.0f);
	m_cam_h += (target_cam_h - m_cam_h) * 0.08f;

	const float horizon = static_cast<float>(h) * 0.36f + sinf(m_time * 0.6f) * 1.5f;
	const float scale_h = static_cast<float>(h) * 0.17f;

	// Ray-march front-to-back with deep draw distance
	constexpr float Z_MAX = 145.0f;
	for (float z = 4.0f; z < Z_MAX; z += 0.75f + z * 0.018f) {
		// Wide panoramic frustum
		const float spread = z * 0.90f;
		const float pl_x = m_pos_x + (cos_a * z - sin_a * spread);
		const float pl_y = m_pos_y + (sin_a * z + cos_a * spread);
		const float pr_x = m_pos_x + (cos_a * z + sin_a * spread);
		const float pr_y = m_pos_y + (sin_a * z - cos_a * spread);

		const float step_x = (pr_x - pl_x) / static_cast<float>(w);
		const float step_y = (pr_y - pl_y) / static_cast<float>(w);

		float rx = pl_x;
		float ry = pl_y;
		const float inv_z = scale_h / z;
		const float fog_f = std::max(0.0f, std::min(1.0f, (z - 22.0f) / (Z_MAX - 22.0f)));
		const uint8_t fog = static_cast<uint8_t>(fog_f * 235.0f);

		for (int x = 0; x < w; ++x) {
			const int mx = static_cast<int>(floorf(rx)) & MAP_MASK;
			const int my = static_cast<int>(floorf(ry)) & MAP_MASK;
			const int map_idx = my * MAP_SIZE + mx;

			int screen_y = static_cast<int>((m_cam_h - static_cast<float>(m_height[map_idx])) * inv_z + horizon);
			if (screen_y < 0) screen_y = 0;

			if (screen_y < m_ybuf[x]) {
				const uint16_t col = lerpRgb565(m_color[map_idx], sky_hor, fog);
				for (int py = screen_y; py < m_ybuf[x]; ++py) {
					m_fb[static_cast<size_t>(py) * w + x] = col;
				}
				m_ybuf[x] = static_cast<int16_t>(screen_y);
			}

			rx += step_x;
			ry += step_y;
		}
	}

	FastHub75::blitRgb565(m_matrix, m_fb.data());
}
