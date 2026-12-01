#include "WarpSpace.h"
#include "FastHub75.h"
#include <algorithm>
#include <cmath>

namespace {

inline uint16_t blendRgb565(uint16_t a, uint16_t b, uint8_t t)
{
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

// Fast 50% RGB565 fade for silky hyperspace motion trails
inline void fadeFramebuffer(uint16_t *fb, size_t count)
{
	for (size_t i = 0; i < count; ++i) {
		if (fb[i]) {
			fb[i] = static_cast<uint16_t>((fb[i] >> 1) & 0x7BEF);
		}
	}
}

} // namespace

WarpSpace::WarpSpace(
	Adafruit_GFX &matrix,
	uint8_t star_count,
	uint8_t speed,
	bool auto_warp,
	uint16_t warp_tint
) :
	Effect(matrix),
	m_speed(speed < 1 ? 1 : speed),
	m_auto_warp(auto_warp),
	m_warp_tint(warp_tint),
	m_rng_state(micros() | 1u)
{
	const uint8_t count = std::max<uint8_t>(20, star_count);
	m_stars.resize(count);
	for (Star &s : m_stars) {
		respawnStar(s, true);
	}
}

void WarpSpace::respawnStar(Star &s, bool random_z)
{
	const uint32_t r1 = fastRand(m_rng_state);
	const uint32_t r2 = fastRand(m_rng_state);

	// Keep stars outside the dead-center 0.04 radius so they don't pop at vanishing point
	float nx = (static_cast<float>(r1 & 0xFFFF) / 32767.5f) - 1.0f;
	float ny = (static_cast<float>((r1 >> 16) & 0xFFFF) / 32767.5f) - 1.0f;
	if (fabsf(nx) < 0.05f && fabsf(ny) < 0.05f) {
		nx = (nx >= 0.0f) ? 0.12f : -0.12f;
	}

	s.x = nx * 1.4f;
	s.y = ny * 0.9f;
	s.z = random_z ? (0.08f + (static_cast<float>(r2 & 0xFF) / 255.0f) * 0.92f) : 1.0f;
	s.prev_z = s.z;

	// Natural star temperature mix: mostly white/blue-white, occasional warm gold/tint
	const uint8_t kind = static_cast<uint8_t>((r2 >> 8) % 10);
	if (kind < 5) {
		s.color = color565(255, 255, 255);
	} else if (kind < 8) {
		s.color = m_warp_tint;
	} else {
		s.color = color565(255, 215, 140);
	}
}

void WarpSpace::drawStreak(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t col, int16_t w, int16_t h)
{
	int16_t dx = abs(x1 - x0);
	int16_t dy = -abs(y1 - y0);
	int16_t sx = (x0 < x1) ? 1 : -1;
	int16_t sy = (y0 < y1) ? 1 : -1;
	int16_t err = dx + dy;

	for (int steps = 0; steps < 96; ++steps) {
		if (x0 >= 0 && x0 < w && y0 >= 0 && y0 < h) {
			m_fb[static_cast<size_t>(y0) * w + x0] = col;
		}
		if (x0 == x1 && y0 == y1) break;
		const int16_t e2 = err * 2;
		if (e2 >= dy) { err += dy; x0 += sx; }
		if (e2 <= dx) { err += dx; y0 += sy; }
	}
}

void WarpSpace::render()
{
	const int16_t w = m_matrix.width();
	const int16_t h = m_matrix.height();
	if (w <= 0 || h <= 0) return;

	const size_t fb_size = static_cast<size_t>(w) * h;
	if (m_fb.size() != fb_size) {
		m_fb.assign(fb_size, 0);
	} else {
		fadeFramebuffer(m_fb.data(), fb_size);
	}

	m_phase += 0.025f;
	if (m_phase > 628.3185f) m_phase -= 628.3185f;

	// Gentle spaceship banking of the vanishing point
	const float cx = (w * 0.5f) + cosf(m_phase * 0.7f) * (w * 0.12f);
	const float cy = (h * 0.5f) + sinf(m_phase * 1.1f) * (h * 0.14f);
	const float proj_x = static_cast<float>(w) * 0.55f;
	const float proj_y = static_cast<float>(h) * 0.90f;

	// Optional cyclic hyperspace surge: cruises, then surges into warp drive
	float warp_mult = 1.0f;
	float warp_t = 0.0f;
	if (m_auto_warp) {
		const float wave = 0.5f + 0.5f * sinf(m_phase * 0.45f);
		warp_t = wave * wave * wave; // sharp surge peaks
		warp_mult = 0.65f + 2.8f * warp_t;
	}

	const float dz = static_cast<float>(m_speed) * 0.0028f * warp_mult;

	for (Star &s : m_stars) {
		s.prev_z = s.z;
		s.z -= dz;
		if (s.z <= 0.03f) {
			respawnStar(s, false);
			continue;
		}

		const float inv_z  = 1.0f / s.z;
		const float inv_pz = 1.0f / s.prev_z;
		const int16_t sx0 = static_cast<int16_t>(cx + (s.x * inv_pz) * proj_x);
		const int16_t sy0 = static_cast<int16_t>(cy + (s.y * inv_pz) * proj_y);
		const int16_t sx1 = static_cast<int16_t>(cx + (s.x * inv_z)  * proj_x);
		const int16_t sy1 = static_cast<int16_t>(cy + (s.y * inv_z)  * proj_y);

		if ((sx1 < -8 || sx1 >= w + 8 || sy1 < -8 || sy1 >= h + 8) &&
		    (sx0 < 0 || sx0 >= w || sy0 < 0 || sy0 >= h)) {
			respawnStar(s, false);
			continue;
		}

		// Brightness ramps up as star approaches; shifts toward warp_tint during hyperspace surge
		const uint8_t bright = static_cast<uint8_t>(std::min(255.0f, (1.05f - s.z) * 255.0f));
		uint16_t col = scaleRgb565(s.color, bright);
		if (warp_t > 0.15f) {
			col = blendRgb565(col, m_warp_tint, static_cast<uint8_t>(warp_t * 140.0f));
		}

		drawStreak(sx0, sy0, sx1, sy1, col, w, h);
	}

	FastHub75::blitRgb565(m_matrix, m_fb.data());
}
