#include "Aurora.h"
#include "FastHub75.h"
#include <algorithm>
#include <cmath>

namespace {

struct Rgb8 {
	int r;
	int g;
	int b;
};

// 4x4 Bayer dithering matrix (0..15) for smooth RGB565 gradients on low-brightness LEDs
constexpr uint8_t BAYER4[4][4] = {
	{  0,  8,  2, 10 },
	{ 12,  4, 14,  6 },
	{  3, 11,  1,  9 },
	{ 15,  7, 13,  5 }
};

inline uint16_t ditherRgb565(int r, int g, int b, int x, int y)
{
	const int d = static_cast<int>(BAYER4[y & 3][x & 3]); // 0..15
	// RGB565 has 8-step quantization on R/B (3 LSBs) and 4-step on G (2 LSBs)
	const int dr = (d >> 1); // 0..7
	const int dg = (d >> 2); // 0..3
	const int rr = std::max(0, std::min(255, r + dr));
	const int gg = std::max(0, std::min(255, g + dg));
	const int bb = std::max(0, std::min(255, b + dr));
	return static_cast<uint16_t>(((rr & 0xF8) << 8) | ((gg & 0xFC) << 3) | (bb >> 3));
}

inline uint32_t nextRand(uint32_t &state)
{
	state ^= state << 13;
	state ^= state >> 17;
	state ^= state << 5;
	return state;
}

} // namespace

Aurora::Aurora(Adafruit_GFX &matrix, uint8_t palette, uint8_t speed)
	: Effect(matrix),
	  m_palette(palette),
	  m_speed(speed < 1 ? 1 : speed)
{
	initScene(m_matrix.width(), m_matrix.height());
}

void Aurora::initScene(int w, int h)
{
	m_mountain_y.resize(std::max(1, w));
	const int lake_y = (h * 2) / 3; // ~21 on 32px
	for (int x = 0; x < w; ++x) {
		const float fx = static_cast<float>(x) * 0.065f;
		const float ridge = 3.5f * fabsf(sinf(fx)) + 2.0f * fabsf(sinf(fx * 2.3f + 1.1f)) + 1.0f * sinf(fx * 5.0f);
		const int my = std::max(4, lake_y - 1 - static_cast<int>(ridge));
		m_mountain_y[x] = static_cast<uint8_t>(my);
	}

	// Organic, non-lattice starfield above the mountains
	m_stars.clear();
	if (w > 0 && lake_y > 2) {
		uint32_t rng = 0xA51F39D7u ^ (static_cast<uint32_t>(w) * 2654435761u);
		const int target_stars = std::max(20, (w * lake_y) / 90);
		for (int i = 0; i < target_stars * 3 && static_cast<int>(m_stars.size()) < target_stars; ++i) {
			const uint16_t sx = static_cast<uint16_t>(nextRand(rng) % static_cast<uint32_t>(w));
			const uint8_t  sy = static_cast<uint8_t>(nextRand(rng) % static_cast<uint32_t>(lake_y - 1));
			if (sy >= m_mountain_y[sx]) continue;
			Star s;
			s.x      = sx;
			s.y      = sy;
			s.phase  = static_cast<uint8_t>(nextRand(rng) & 0xFF);
			s.speed  = static_cast<uint8_t>(1 + (nextRand(rng) % 3));
			s.bright = static_cast<uint8_t>(115 + (nextRand(rng) % 120));
			m_stars.push_back(s);
		}
	}
}

void Aurora::render()
{
	const int w = m_matrix.width();
	const int h = m_matrix.height();
	if (w <= 0 || h <= 0) return;

	if (static_cast<int>(m_fb.size()) != w * h) {
		m_fb.resize(static_cast<size_t>(w) * h);
		initScene(w, h);
	}

	m_phase += static_cast<float>(m_speed) * 0.009f;
	if (m_phase > 628.3185f) m_phase -= 628.3185f;

	const int lake_y = (h * 2) / 3;

	// Select two aurora ribbon colors (low = bright lower curtain edge, high = upper veil)
	Rgb8 col_low, col_high;
	if (m_palette == 1) { // Arctic Cyan / Blue
		col_low  = { 15, 240, 255 };
		col_high = { 70, 95, 255 };
	} else if (m_palette == 2) { // Solar Crimson / Gold
		col_low  = { 255, 195, 30 };
		col_high = { 235, 35, 125 };
	} else { // Classic Emerald / Violet
		col_low  = { 25, 255, 120 };
		col_high = { 170, 55, 255 };
	}

	// Render sky + aurora curtains + mountains into an 8-bit RGB buffer for the upper 2/3,
	// so both dithered output and lake reflection stay smooth.
	static std::vector<uint8_t> sky_rgb;
	sky_rgb.resize(static_cast<size_t>(w) * lake_y * 3);

	for (int x = 0; x < w; ++x) {
		const float fx = static_cast<float>(x) * 0.052f;
		const float curtain1 = 0.5f + 0.5f * sinf(fx + m_phase + 0.85f * sinf(fx * 0.42f - m_phase * 0.55f));
		const float curtain2 = 0.5f + 0.5f * sinf(fx * 1.55f - m_phase * 1.25f + 2.1f);
		const float ray = 0.78f + 0.22f * sinf(static_cast<float>(x) * 0.45f + m_phase * 1.8f);
		const float base_y = 10.5f + 4.5f * sinf(fx * 0.65f + m_phase * 0.75f);
		const int m_top = m_mountain_y[x];

		for (int y = 0; y < lake_y; ++y) {
			int r, g, b;
			if (y >= m_top) {
				// Mountain silhouette with subtle moonlit ridge edge
				if (y == m_top) {
					r = 16; g = 24; b = 42;
				} else {
					const int depth = y - m_top;
					r = std::max(4, 10 - depth);
					g = std::max(6, 14 - depth);
					b = std::max(12, 24 - depth);
				}
			} else {
				// Smooth midnight-to-twilight sky gradient
				const float sky_t = static_cast<float>(y) / static_cast<float>(std::max(1, lake_y - 1));
				r = static_cast<int>(1.0f + sky_t * 4.0f);
				g = static_cast<int>(3.0f + sky_t * 9.0f);
				b = static_cast<int>(12.0f + sky_t * 18.0f);

				// Vertical aurora curtain intensity peaking near base_y and trailing upward
				const float dy = base_y - static_cast<float>(y);
				if (dy > -2.5f) {
					const float vert = (dy < 0.0f) ? (1.0f + dy * 0.4f) : expf(-dy * 0.145f);
					const float i1 = vert * curtain1 * curtain1 * ray;
					const float i2 = vert * curtain2 * curtain2 * 0.72f;
					r += static_cast<int>(i1 * col_low.r + i2 * col_high.r);
					g += static_cast<int>(i1 * col_low.g + i2 * col_high.g);
					b += static_cast<int>(i1 * col_low.b + i2 * col_high.b);
				}
			}

			const size_t idx = (static_cast<size_t>(y) * w + x) * 3;
			sky_rgb[idx + 0] = static_cast<uint8_t>(std::min(255, r));
			sky_rgb[idx + 1] = static_cast<uint8_t>(std::min(255, g));
			sky_rgb[idx + 2] = static_cast<uint8_t>(std::min(255, b));
		}
	}

	// Overlay organic twinkling stars in open sky (dimmed behind bright aurora)
	for (const Star &s : m_stars) {
		if (s.x >= w || s.y >= lake_y) continue;
		const size_t idx = (static_cast<size_t>(s.y) * w + s.x) * 3;
		const float tw = 0.65f + 0.35f * sinf(m_phase * static_cast<float>(s.speed) * 2.2f + static_cast<float>(s.phase) * 0.0246f);
		const int sb = static_cast<int>(static_cast<float>(s.bright) * tw);
		sky_rgb[idx + 0] = static_cast<uint8_t>(std::min(255, static_cast<int>(sky_rgb[idx + 0]) + sb));
		sky_rgb[idx + 1] = static_cast<uint8_t>(std::min(255, static_cast<int>(sky_rgb[idx + 1]) + sb));
		sky_rgb[idx + 2] = static_cast<uint8_t>(std::min(255, static_cast<int>(sky_rgb[idx + 2]) + std::min(255, sb + 12)));
	}

	// Dither sky + mountains to RGB565
	for (int y = 0; y < lake_y; ++y) {
		for (int x = 0; x < w; ++x) {
			const size_t idx = (static_cast<size_t>(y) * w + x) * 3;
			m_fb[static_cast<size_t>(y) * w + x] = ditherRgb565(sky_rgb[idx], sky_rgb[idx + 1], sky_rgb[idx + 2], x, y);
		}
	}

	// 2. Render clear waterline at y == lake_y and rippled lake reflection below
	for (int y = lake_y; y < h; ++y) {
		const int d = y - lake_y;
		if (d == 0) {
			// Crisp shoreline / water horizon shimmer
			for (int x = 0; x < w; ++x) {
				const size_t top_idx = (static_cast<size_t>(std::max(0, lake_y - 2)) * w + x) * 3;
				const float shimmer = 0.5f + 0.5f * sinf(static_cast<float>(x) * 0.35f - m_phase * 2.2f);
				const int r = 18 + static_cast<int>(shimmer * 14.0f) + (sky_rgb[top_idx + 0] >> 3);
				const int g = 34 + static_cast<int>(shimmer * 18.0f) + (sky_rgb[top_idx + 1] >> 3);
				const int b = 52 + static_cast<int>(shimmer * 22.0f) + (sky_rgb[top_idx + 2] >> 3);
				m_fb[static_cast<size_t>(y) * w + x] = ditherRgb565(r, g, b, x, y);
			}
			continue;
		}

		const int src_y = std::max(0, lake_y - 1 - d * 2);
		const float ripple_f = sinf(static_cast<float>(d) * 1.35f + m_phase * 2.8f) * (1.2f + 0.12f * d);
		const int ripple_dx = static_cast<int>(roundf(ripple_f));
		const float fade = std::max(0.24f, 0.58f - static_cast<float>(d) * 0.03f);
		const float wave_crest = 0.5f + 0.5f * sinf(static_cast<float>(d) * 2.1f - m_phase * 3.2f);

		for (int x = 0; x < w; ++x) {
			const int sx = std::max(0, std::min(w - 1, x + ripple_dx));
			const size_t sidx = (static_cast<size_t>(src_y) * w + sx) * 3;
			const int r = 2 + static_cast<int>(sky_rgb[sidx + 0] * fade);
			const int g = 7 + static_cast<int>(sky_rgb[sidx + 1] * fade);
			const int b = 18 + static_cast<int>(sky_rgb[sidx + 2] * fade + wave_crest * 7.0f);
			m_fb[static_cast<size_t>(y) * w + x] = ditherRgb565(r, g, b, x, y);
		}
	}

	FastHub75::blitRgb565(m_matrix, m_fb.data());
}
