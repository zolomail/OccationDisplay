#include "CalendarCandle.h"
#include "FastHub75.h"
#include <algorithm>
#include <cmath>

namespace {

inline uint32_t hashU32(uint32_t x)
{
	x ^= x >> 16;
	x *= 0x7feb352dU;
	x ^= x >> 15;
	x *= 0x846ca68bU;
	x ^= x >> 16;
	return x;
}

inline uint16_t addRgb565(uint16_t a, uint8_t dr, uint8_t dg, uint8_t db)
{
	uint8_t r, g, b;
	unpackRgb565(a, r, g, b);
	return color565(
		static_cast<uint8_t>(std::min(255, static_cast<int>(r) + dr)),
		static_cast<uint8_t>(std::min(255, static_cast<int>(g) + dg)),
		static_cast<uint8_t>(std::min(255, static_cast<int>(b) + db))
	);
}

} // namespace

CalendarCandle::CalendarCandle(
	Adafruit_GFX &matrix,
	const struct tm &time,
	uint16_t candle_color,
	uint8_t preview_day,
	uint8_t flame_speed)
	: Effect(matrix),
	  m_time(time),
	  m_candle_color(candle_color),
	  m_preview_day(preview_day),
	  m_flame_speed(flame_speed < 1 ? 1 : flame_speed)
{
}

float CalendarCandle::computeBurnedDays() const
{
	if (m_preview_day >= 1 && m_preview_day <= 24) {
		// Show the selected day partway burned (with smooth subtle burn)
		return static_cast<float>(m_preview_day - 1) + 0.5f;
	}
	if (m_time.tm_year >= 120 && m_time.tm_mon == 11) {
		const float day_frac = static_cast<float>(m_time.tm_hour * 60 + m_time.tm_min) / 1440.0f;
		const float burned = static_cast<float>(m_time.tm_mday - 1) + day_frac;
		return std::max(0.0f, std::min(24.0f, burned));
	}
	// Outside December (or before NTP sync), show mid-Advent demo state
	return 11.5f;
}

void CalendarCandle::drawPineCluster(int cx, int cy, float rx, float ry, uint8_t seed, int w, int h)
{
	const int y0 = std::max(0, cy - static_cast<int>(ceilf(ry)));
	const int y1 = std::min(h - 1, cy + static_cast<int>(ceilf(ry)));
	const int x0 = std::max(0, cx - static_cast<int>(ceilf(rx)));
	const int x1 = std::min(w - 1, cx + static_cast<int>(ceilf(rx)));
	if (x0 > x1 || y0 > y1) return;

	const float inv_rx = 1.0f / std::max(1.0f, rx);
	const float inv_ry = 1.0f / std::max(1.0f, ry);

	for (int py = y0; py <= y1; ++py) {
		const float dy = (static_cast<float>(py - cy)) * inv_ry;
		const float dy2 = dy * dy;
		const float row_lit = 0.58f + 0.42f * (0.5f - 0.5f * dy);
		uint16_t *row = m_fb.data() + static_cast<size_t>(py) * w;

		for (int px = x0; px <= x1; ++px) {
			const float dx = (static_cast<float>(px - cx)) * inv_rx;
			const float dist2 = dx * dx + dy2;
			if (dist2 > 1.15f) continue;

			const uint32_t nh = hashU32((static_cast<uint32_t>(px) * 193U) ^ (static_cast<uint32_t>(py) * 83U) ^ seed);
			if (dist2 > 0.65f) {
				const float spike = 0.65f + 0.50f * (static_cast<float>(nh & 0xFF) * (1.0f / 255.0f));
				if (dist2 > spike) continue;
			}

			const float var = 0.72f + 0.28f * (static_cast<float>((nh >> 8) & 0xFF) * (1.0f / 255.0f));
			const uint8_t g = static_cast<uint8_t>(std::min(255.0f, 36.0f + 175.0f * row_lit * var));
			row[px] = color565(static_cast<uint8_t>(g >> 3), g, static_cast<uint8_t>(g >> 2));
		}
	}
}

void CalendarCandle::drawBauble(int bx, int by, int r, uint16_t base_col, int w, int h)
{
	const float r2 = static_cast<float>(r * r) + 0.35f;
	const float inv_r2 = 1.0f / r2;
	for (int dy = -r; dy <= r; ++dy) {
		const int py = by + dy;
		if (py < 0 || py >= h) continue;
		uint16_t *row = m_fb.data() + static_cast<size_t>(py) * w;
		for (int dx = -r; dx <= r; ++dx) {
			const int px = bx + dx;
			if (px < 0 || px >= w) continue;
			const float d2 = static_cast<float>(dx * dx + dy * dy);
			if (d2 > r2) continue;

			if (dx == -r / 2 && dy == -r / 2) {
				row[px] = color565(255, 255, 255);
			} else {
				const float nz = sqrtf(std::max(0.0f, 1.0f - d2 * inv_r2));
				const uint8_t shade = static_cast<uint8_t>(105.0f + 150.0f * nz);
				row[px] = scaleRgb565(base_col, shade);
			}
		}
	}
}

void CalendarCandle::drawHolder(int holder_x, int cy, int candle_r, int w, int h)
{
	// Classical brass/gold candle cup at the left base of the candle
	const int cup_r = candle_r + 2;
	for (int dy = -cup_r; dy <= cup_r; ++dy) {
		const int py = cy + dy;
		if (py < 0 || py >= h) continue;
		const float ny = static_cast<float>(dy) / static_cast<float>(cup_r);
		const float nz = sqrtf(std::max(0.0f, 1.0f - ny * ny));
		const uint8_t shade = static_cast<uint8_t>(95.0f + 160.0f * nz);
		const uint16_t brass = scaleRgb565(color565(225, 175, 45), shade);
		const uint16_t rim   = scaleRgb565(color565(255, 220, 95), shade);
		uint16_t *row = m_fb.data() + static_cast<size_t>(py) * w;

		for (int dx = -4; dx <= 2; ++dx) {
			const int px = holder_x + dx;
			if (px >= 0 && px < w) {
				row[px] = (dx >= 1) ? rim : brass;
			}
		}
	}
}

void CalendarCandle::drawCandleBody(int base_x, int tip_x, int full_tip_x, int cy, int candle_r, float tip_frac, int w, int h)
{
	if (tip_x <= base_x) return;

	uint8_t cr0, cg0, cb0;
	unpackRgb565(m_candle_color, cr0, cg0, cb0);

	const float full_len = static_cast<float>(std::max(24, full_tip_x - base_x));
	const float day_step = full_len / 24.0f;
	const int min_y = std::max(0, cy - candle_r);
	const int max_y = std::min(h - 1, cy + candle_r);

	// 1. Cylindrical wax body with subsurface warm flame glow near tip_x
	for (int py = min_y; py <= max_y; ++py) {
		const int dy = py - cy;
		const float ny = static_cast<float>(dy) / static_cast<float>(candle_r);
		const float nz = sqrtf(std::max(0.0f, 1.0f - ny * ny));
		const float cyl_lit = 0.48f + 0.52f * nz - 0.14f * ny;
		uint16_t *row = m_fb.data() + static_cast<size_t>(py) * w;

		for (int px = base_x; px <= tip_x && px < w; ++px) {
			if (px < 0) continue;

			// Scooped melted rim at the right tip (wick end)
			const int dist_from_tip = tip_x - px;
			if (dist_from_tip == 0 && abs(dy) > candle_r - 2) continue;
			if (dist_from_tip == 1 && abs(dy) > candle_r - 1) continue;

			// Warm amber subsurface glow fading away from the flame
			const float glow = (dist_from_tip < 18) ? expf(-static_cast<float>(dist_from_tip) * 0.18f) * (0.45f + 0.55f * nz) : 0.0f;
			const int r = std::min(255, static_cast<int>(cr0 * cyl_lit + glow * 85.0f));
			const int g = std::min(255, static_cast<int>(cg0 * cyl_lit + glow * 40.0f));
			const int b = std::min(255, static_cast<int>(cb0 * cyl_lit - glow * 20.0f));
			row[px] = color565(static_cast<uint8_t>(std::max(0, r)), static_cast<uint8_t>(std::max(0, g)), static_cast<uint8_t>(std::max(0, b)));
		}
	}

	// Small melted wax drip on the underside near the tip
	const int drip_x = tip_x - 3;
	if (drip_x > base_x + 2 && drip_x < w) {
		const int drip_y = cy + candle_r;
		if (drip_y < h) {
			m_fb[static_cast<size_t>(drip_y) * w + drip_x] = scaleRgb565(m_candle_color, 210);
			if (drip_y + 1 < h) {
				m_fb[static_cast<size_t>(drip_y + 1) * w + drip_x] = scaleRgb565(m_candle_color, 175);
			}
		}
	}

	// 2. 24 Day indicator marks (Day 24 near base_x .. Day 1 near full_tip_x)
	const uint16_t mark_red  = color565(195, 30, 35);
	const uint16_t mark_gold = color565(220, 165, 35);
	for (int d = 1; d <= 24; ++d) {
		// Position of day d along the candle (day 24 at base, day 1 at tip)
		const float pos = static_cast<float>(base_x) + static_cast<float>(25 - d) * day_step - day_step * 0.5f;
		const int mx = static_cast<int>(roundf(pos));
		if (mx <= base_x + 1 || mx >= tip_x - 2 || mx >= w) continue;

		const bool is_major = (d == 24) || (d % 5 == 0);
		const int half_tick = is_major ? (candle_r - 2) : (candle_r / 2);
		const uint16_t col = is_major ? mark_gold : mark_red;
		for (int dy = -half_tick; dy <= half_tick; ++dy) {
			const int py = cy + dy;
			if (py < 0 || py >= h) continue;
			const float ny = static_cast<float>(dy) / static_cast<float>(candle_r);
			const float nz = sqrtf(std::max(0.0f, 1.0f - ny * ny));
			const uint8_t shade = static_cast<uint8_t>(120.0f + 135.0f * nz);
			m_fb[static_cast<size_t>(py) * w + mx] = scaleRgb565(col, shade);
		}
	}
	(void)tip_frac;
}

void CalendarCandle::drawFlame(int wick_x, int cy, int w, int h)
{
	// Charred wick extending rightward
	for (int dx = 1; dx <= 3; ++dx) {
		const int px = wick_x + dx;
		if (px >= 0 && px < w) {
			m_fb[static_cast<size_t>(cy) * w + px] = (dx == 3) ? color565(255, 140, 30) : color565(35, 25, 20);
		}
	}

	const float flicker_len = 1.0f + 0.16f * sinf(m_phase * 2.3f) + 0.08f * cosf(m_phase * 5.1f);
	const float flicker_y   = 1.1f * sinf(m_phase * 1.9f) + 0.6f * cosf(m_phase * 4.3f);
	const float flame_len   = 15.0f * flicker_len;
	const int fx0 = wick_x - 3;
	const int fx1 = std::min(w - 1, wick_x + static_cast<int>(ceilf(flame_len)) + 6);
	const int fy0 = std::max(0, cy - 10);
	const int fy1 = std::min(h - 1, cy + 9);

	// Soft warm ambient halo + teardrop flame oriented sideways with gentle upward curl
	for (int py = fy0; py <= fy1; ++py) {
		uint16_t *row = m_fb.data() + static_cast<size_t>(py) * w;
		for (int px = std::max(0, fx0); px <= fx1; ++px) {
			const float dx = static_cast<float>(px - (wick_x + 3));
			const float u = dx / flame_len; // 0 at wick tip, 1 at flame tip

			// Flame centerline curls slightly upward (-y) as it extends right, plus flicker
			const float center_y = static_cast<float>(cy) - (u > 0.0f ? (1.8f * u * u + flicker_y * u) : 0.0f);
			const float dy = static_cast<float>(py) - center_y;

			// Ambient glow around flame
			const float glow_d2 = (dx - 3.5f) * (dx - 3.5f) * 0.028f + dy * dy * 0.045f;
			if (glow_d2 < 1.8f) {
				const float g_int = expf(-glow_d2 * 1.8f) * 0.35f;
				row[px] = addRgb565(
					row[px],
					static_cast<uint8_t>(g_int * 210.0f),
					static_cast<uint8_t>(g_int * 105.0f),
					static_cast<uint8_t>(g_int * 20.0f)
				);
			}

			// Flame body for u in [-0.12 .. 1.05]
			if (u >= -0.12f && u <= 1.05f) {
				const float profile = (u < 0.0f)
					? (1.0f + u * 6.0f)
					: (1.0f - u) * (0.45f + 0.85f * sqrtf(std::max(0.0f, u)));
				const float half_h = std::max(0.45f, 3.6f * profile);
				const float dist = fabsf(dy) / half_h;
				if (dist <= 1.0f) {
					const float core = 1.0f - dist;
					if (u < 0.16f && dist < 0.55f) {
						// Hot blue-white base at wick
						row[px] = color565(180, 225, 255);
					} else if (core > 0.55f && u < 0.62f) {
						// Bright white-yellow inner core
						row[px] = color565(255, 250, 195);
					} else if (core > 0.28f && u < 0.82f) {
						// Golden yellow mid-flame
						row[px] = color565(255, 195, 35);
					} else {
						// Warm orange-red outer tip
						row[px] = color565(255, 85, 10);
					}
				}
			}
		}
	}
}

void CalendarCandle::render()
{
	const int w = m_matrix.width();
	const int h = m_matrix.height();
	if (w <= 0 || h <= 0) return;

	if (static_cast<int>(m_fb.size()) != w * h) {
		m_fb.resize(static_cast<size_t>(w) * h);
	}

	// Dark cozy winter background
	std::fill(m_fb.begin(), m_fb.end(), color565(2, 5, 14));

	m_phase += static_cast<float>(m_flame_speed) * 0.035f;
	if (m_phase > 628.3185f) m_phase -= 628.3185f;

	const int cy = h / 2;
	const int candle_r = std::max(5, std::min(8, h / 4));
	const int base_x = std::min(34, w / 4);
	const int full_tip_x = std::max(base_x + 24, w - 26);

	const float burned_days = computeBurnedDays();
	const float remain_frac = std::max(0.0f, std::min(1.0f, 1.0f - (burned_days / 24.0f)));
	const int tip_x = base_x + static_cast<int>(roundf(remain_frac * static_cast<float>(full_tip_x - base_x)));

	// 1. Candle body + 24 day ticks
	drawCandleBody(base_x, tip_x, full_tip_x, cy, candle_r, remain_frac, w, h);

	// 2. Classical brass holder & pine needle decoration at the left base
	drawHolder(base_x - 1, cy, candle_r, w, h);
	drawPineCluster(base_x - 16, cy - 8, 13.0f, 7.0f, 11, w, h);
	drawPineCluster(base_x - 18, cy + 8, 14.0f, 7.0f, 29, w, h);
	drawPineCluster(base_x - 10, cy,     10.0f, 9.5f, 47, w, h);
	drawPineCluster(base_x - 24, cy,      9.0f, 6.5f, 73, w, h);

	// Classic red berries & gold baubles nestled in the pine branches
	drawBauble(base_x - 12, cy - 5, 2, color565(235, 25, 35),  w, h);
	drawBauble(base_x - 15, cy + 6, 2, color565(255, 200, 35), w, h);
	drawBauble(base_x - 22, cy - 2, 2, color565(235, 25, 35),  w, h);
	drawBauble(base_x - 8,  cy + 9, 1, color565(235, 25, 35),  w, h);
	drawBauble(base_x - 26, cy + 5, 1, color565(255, 200, 35), w, h);

	// 3. Animated flame at the burning tip
	drawFlame(tip_x, cy, w, h);

	FastHub75::blitRgb565(m_matrix, m_fb.data());
}
