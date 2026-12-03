#include "WindDebris.h"
#include <cmath>

namespace {

constexpr uint16_t AUTUMN_DEBRIS_COLORS[] = {
	color565(180,  70,  15), // burnt orange
	color565(220, 140,  20), // warm gold
	color565(150,  35,  15), // russet red
	color565(120,  65,  25), // dry leaf brown
	color565(240, 185,  60), // pale amber
};

constexpr uint16_t WINTER_DEBRIS_COLORS[] = {
	color565(255, 255, 255), // pure snow white
	color565(175, 230, 255), // ice blue
	color565(130, 210, 255), // frost cyan
	color565(200, 215, 245), // silver ice
	color565(100, 175, 240), // deep winter blue
};

} // namespace

WindDebris::WindDebris(Adafruit_GFX &matrix, uint8_t count, uint8_t wind_speed, uint8_t theme)
	: Effect(matrix),
	  m_wind_speed(wind_speed < 1 ? 1 : wind_speed),
	  m_rng_state(micros() | 1u)
{
	const int16_t w = std::max<int16_t>(1, m_matrix.width());
	const int16_t h = std::max<int16_t>(1, m_matrix.height());
	m_particles.reserve(count);

	const uint16_t* palette = (theme == 1) ? WINTER_DEBRIS_COLORS : AUTUMN_DEBRIS_COLORS;
	const size_t pal_len = (theme == 1)
		? (sizeof(WINTER_DEBRIS_COLORS) / sizeof(WINTER_DEBRIS_COLORS[0]))
		: (sizeof(AUTUMN_DEBRIS_COLORS) / sizeof(AUTUMN_DEBRIS_COLORS[0]));

	for (uint8_t i = 0; i < count; ++i) {
		const uint32_t r1 = fastRand(m_rng_state);
		const uint32_t r2 = fastRand(m_rng_state);
		Particle p;
		p.x     = static_cast<int32_t>(r1 % static_cast<uint32_t>(w)) << 8;
		p.y     = static_cast<int32_t>((r1 >> 16) % static_cast<uint32_t>(h)) << 8;
		p.vx    = static_cast<int16_t>(140 + (r2 & 0xFF)); // ~0.55..1.55 px/frame base
		p.vy    = static_cast<int16_t>(static_cast<int32_t>((r2 >> 8) & 0x7F) - 48); // slight flutter
		p.len   = ((r2 >> 15) & 3) == 0 ? 2 : 1;
		p.color = palette[(r2 >> 17) % pal_len];
		m_particles.push_back(p);
	}
}

void WindDebris::render()
{
	const int16_t w = m_matrix.width();
	const int16_t h = m_matrix.height();
	if (w <= 0 || h <= 0) return;

	m_gust_phase += 0.035f;
	if (m_gust_phase > 6.2831853f) m_gust_phase -= 6.2831853f;

	// Wind gust multiplier in Q8.8 (roughly 0.7x..1.5x of m_wind_speed)
	const int32_t gust_q8 = static_cast<int32_t>((1.1f + 0.4f * sinf(m_gust_phase)) * static_cast<float>(m_wind_speed) * 52.0f);
	const int32_t gust_vy = static_cast<int32_t>(cosf(m_gust_phase * 2.0f) * 28.0f);
	const int32_t w_q8    = static_cast<int32_t>(w) << 8;
	const int32_t h_q8    = static_cast<int32_t>(h) << 8;

	for (Particle &p : m_particles) {
		p.x += (p.vx * gust_q8) >> 8;
		p.y += p.vy + gust_vy;

		if (p.x >= w_q8) {
			p.x -= w_q8;
			p.y = static_cast<int32_t>(fastRand(m_rng_state) % static_cast<uint32_t>(h)) << 8;
		}
		if (p.y < 0) p.y += h_q8;
		else if (p.y >= h_q8) p.y -= h_q8;

		const int16_t px = static_cast<int16_t>(p.x >> 8);
		const int16_t py = static_cast<int16_t>(p.y >> 8);
		m_matrix.drawPixel(px, py, p.color);
		if (p.len > 1 && px + 1 < w) {
			m_matrix.drawPixel(px + 1, py, p.color);
		}
	}
}
