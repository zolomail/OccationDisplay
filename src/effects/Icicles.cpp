#include "Icicles.h"
#include <algorithm>
#include <cmath>

namespace {

uint16_t blendToWhite(uint16_t c, uint8_t amount)
{
	if (amount == 0) return c;
	uint8_t r, g, b;
	unpackRgb565(c, r, g, b);
	r = static_cast<uint8_t>(r + (((255 - r) * amount) >> 8));
	g = static_cast<uint8_t>(g + (((255 - g) * amount) >> 8));
	b = static_cast<uint8_t>(b + (((255 - b) * amount) >> 8));
	return color565(r, g, b);
}

} // namespace

Icicles::Icicles(
	Adafruit_GFX &matrix,
	uint8_t max_length,
	uint16_t ice_color,
	uint8_t glint_speed
) :
	Effect(matrix),
	m_max_length(std::max<uint8_t>(4, std::min<uint8_t>(24, max_length))),
	m_glint_speed(glint_speed < 1 ? 1 : glint_speed),
	m_rim_color(blendToWhite(ice_color, 185)),
	m_body_color(ice_color),
	m_shadow_color(scaleRgb565(ice_color, 115)),
	m_highlight_color(blendToWhite(ice_color, 130))
{
	initIcicles(m_matrix.width());
}

void Icicles::initIcicles(int16_t w)
{
	m_icicles.clear();
	if (w <= 0) return;

	uint32_t rng = 0x51C1E5U ^ static_cast<uint32_t>(w);
	int16_t x = 1;
	while (x < w - 1) {
		const uint32_t r = fastRand(rng);
		Icicle ic;
		ic.x      = x;
		ic.half_w = static_cast<uint8_t>(1 + ((r >> 3) % 2)); // 1..2 px half-width
		const uint8_t min_len = 4;
		ic.len    = static_cast<uint8_t>(min_len + ((r >> 8) % (m_max_length - min_len + 1)));
		ic.phase  = static_cast<uint16_t>(r >> 16);
		m_icicles.push_back(ic);

		// Organic spacing between icicles (3..7 px)
		x += static_cast<int16_t>(ic.half_w * 2 + 1 + ((r >> 24) % 4));
	}
}

void Icicles::render()
{
	const int16_t w = m_matrix.width();
	const int16_t h = m_matrix.height();
	if (w <= 0 || h <= 0) return;

	m_tick += m_glint_speed;

	// Thin frost/snow rim along the top edge
	m_matrix.drawFastHLine(0, 0, w, m_rim_color);

	// Sweeping glint wave across the display
	const int16_t sweep_x = static_cast<int16_t>((m_tick >> 2) % static_cast<uint32_t>(w + 40)) - 20;

	for (const Icicle &ic : m_icicles) {
		const int16_t max_y = std::min<int16_t>(h - 1, ic.len);

		// Per-icicle sparkle pulse (peaks smoothly every ~256 ticks)
		const uint8_t pulse_raw = static_cast<uint8_t>(((m_tick >> 1) + ic.phase) & 0xFF);
		const uint8_t sparkle = (pulse_raw < 24) ? static_cast<uint8_t>((24 - pulse_raw) * 10) : 0;

		// Distance from sweeping glint band
		const int16_t sweep_dx = abs(ic.x - sweep_x);
		const uint8_t sweep_glint = (sweep_dx < 10) ? static_cast<uint8_t>((10 - sweep_dx) * 20) : 0;

		for (int16_t y = 1; y <= max_y; ++y) {
			// Taper width from half_w at y=1 down to 0 at tip
			const int16_t cur_hw = (ic.half_w * (ic.len - y)) / ic.len;

			for (int16_t dx = -cur_hw; dx <= cur_hw; ++dx) {
				const int16_t px = ic.x + dx;
				if (px < 0 || px >= w) continue;

				uint16_t col = m_body_color;
				if (dx == -cur_hw && cur_hw > 0) {
					col = m_highlight_color;
				} else if (dx == cur_hw && cur_hw > 0) {
					col = m_shadow_color;
				}

				// Concentrate sparkle near the tip and sweeping glint along the ridge
				uint8_t glint = sweep_glint;
				if (sparkle > 0 && y >= max_y - 2) {
					glint = std::max(glint, sparkle);
				}
				if (glint > 0) {
					col = blendToWhite(col, glint);
				}

				m_matrix.drawPixel(px, y, col);
			}
		}
	}
}
