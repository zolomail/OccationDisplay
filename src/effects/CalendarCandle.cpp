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
	int8_t preview_day,
	uint8_t flame_speed)
	: Effect(matrix),
	  m_time(time),
	  m_candle_color(candle_color),
	  m_preview_day(preview_day),
	  m_flame_speed(flame_speed < 1 ? 1 : flame_speed),
	  m_demo_start_ms(millis())
{
}

float CalendarCandle::computeBurnedDays() const
{
	if (m_preview_day == -1) {
		const uint32_t elapsed_ms = (millis() - m_demo_start_ms) % 60000UL;
		return (static_cast<float>(elapsed_ms) / 60000.0f) * 24.0f;
	}
	if (m_preview_day >= 1 && m_preview_day <= 24) {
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

float CalendarCandle::computeDailyMelt() const
{
	if (m_preview_day == -1) {
		const float total = computeBurnedDays();
		return total - floorf(total);
	}
	if (m_preview_day >= 1 && m_preview_day <= 24) {
		return 0.72f;
	}
	if (m_time.tm_year >= 120) {
		// Daily wax buildup resets at 02:00 every night
		int mins_since_2am = (m_time.tm_hour * 60 + m_time.tm_min) - 120;
		if (mins_since_2am < 0) mins_since_2am += 1440;
		return static_cast<float>(mins_since_2am) / 1440.0f;
	}
	return 0.65f;
}

uint32_t CalendarCandle::currentDaySeed() const
{
	if (m_preview_day == -1) {
		const uint32_t sim_day = static_cast<uint32_t>(floorf(computeBurnedDays()));
		return hashU32((sim_day + 1U) * 73U + 19U);
	}
	if (m_preview_day >= 1 && m_preview_day <= 24) {
		return hashU32(static_cast<uint32_t>(m_preview_day) * 73U + 19U);
	}
	if (m_time.tm_year >= 120) {
		// Keep the same drip pattern across midnight until the 02:00 reset
		int burn_day = m_time.tm_yday;
		if (m_time.tm_hour < 2) burn_day -= 1;
		return hashU32(static_cast<uint32_t>(m_time.tm_year * 372 + burn_day + 100));
	}
	return 0x5A3C9E17U;
}

void CalendarCandle::drawHolderFallback(int holder_x, int cy, int candle_r, int w, int h)
{
	const int cup_r = candle_r + 1;
	for (int dy = -cup_r; dy <= cup_r; ++dy) {
		const int py = cy + dy;
		if (py < 0 || py >= h) continue;
		const float ny = static_cast<float>(dy) / static_cast<float>(cup_r);
		const float nz = sqrtf(std::max(0.0f, 1.0f - ny * ny));
		const uint8_t shade = static_cast<uint8_t>(95.0f + 160.0f * nz);
		const uint16_t brass = scaleRgb565(color565(225, 175, 45), shade);
		uint16_t *row = m_fb.data() + static_cast<size_t>(py) * w;
		for (int dx = -3; dx <= 1; ++dx) {
			const int px = holder_x + dx;
			if (px >= 0 && px < w) row[px] = brass;
		}
	}
}

void CalendarCandle::drawCandleBody(int base_x, int tip_x, int full_tip_x, int cy, int candle_r, int w, int h)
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

	// 2. 24 Day indicator marks (Day 24 near base_x .. Day 1 near full_tip_x)
	const uint16_t mark_red  = color565(195, 30, 35);
	const uint16_t mark_gold = color565(220, 165, 35);
	for (int d = 1; d <= 24; ++d) {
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
}

void CalendarCandle::drawWaxBuildup(int base_x, int tip_x, int cy, int candle_r, float daily_melt, uint32_t day_seed, int w, int h)
{
	if (daily_melt <= 0.02f || tip_x <= base_x + 3) return;

	uint8_t cr, cg, cb;
	unpackRgb565(m_candle_color, cr, cg, cb);
	const uint16_t wax_bright = color565(
		static_cast<uint8_t>(std::min(255, cr + 18)),
		static_cast<uint8_t>(std::min(255, cg + 15)),
		static_cast<uint8_t>(std::min(255, cb + 8))
	);
	const uint16_t wax_mid   = scaleRgb565(m_candle_color, 215);
	const uint16_t wax_shade = scaleRgb565(m_candle_color, 155);
	const uint16_t wax_warm  = color565(
		static_cast<uint8_t>(std::min(255, cr + 25)),
		static_cast<uint8_t>(std::min(255, cg + 5)),
		static_cast<uint8_t>(std::max(0, cb - 25))
	);

	// 1. Soft pooled wax rim near tip_x
	const int pool_w = 1 + static_cast<int>(daily_melt * 3.0f);
	for (int dx = 0; dx < pool_w; ++dx) {
		const int px = tip_x - 1 - dx;
		if (px <= base_x || px >= w) continue;
		const int top_y = cy - candle_r;
		const int bot_y = cy + candle_r;
		if (top_y >= 0 && top_y < h) {
			m_fb[static_cast<size_t>(top_y) * w + px] = (dx == 0) ? wax_warm : wax_bright;
		}
		if (bot_y >= 0 && bot_y < h) {
			m_fb[static_cast<size_t>(bot_y) * w + px] = (dx == 0) ? wax_warm : wax_mid;
		}
	}

	// 2. Organic wax runners creeping along the upper & lower sides (growing from 02:00 to 01:59)
	constexpr int num_top = 4;
	constexpr int num_bot = 5;
	for (int i = 0; i < num_top + num_bot; ++i) {
		const bool is_bot = (i >= num_top);
		const int side_idx = is_bot ? (i - num_top) : i;
		const uint32_t rh = hashU32(day_seed ^ (static_cast<uint32_t>(i + 1) * 97U));

		// Staggered start delay so drips appear gradually across the day
		const float start_at = static_cast<float>(side_idx) * 0.14f + (static_cast<float>(rh & 0x3F) / 255.0f) * 0.08f;
		if (daily_melt <= start_at) continue;

		const float local_t = std::min(1.0f, (daily_melt - start_at) / std::max(0.15f, 1.0f - start_at));
		const float max_len = is_bot
			? (5.0f + static_cast<float>((rh >> 8) % 14))
			: (4.0f + static_cast<float>((rh >> 8) % 10));
		const int run_len = static_cast<int>(ceilf(max_len * local_t));
		if (run_len < 1) continue;

		// Runner sits along the edge and slightly inward (offset 0..2px)
		const int inset = static_cast<int>((rh >> 16) % (is_bot ? 2 : 3));
		const int base_y = is_bot ? (cy + candle_r - inset) : (cy - candle_r + inset);
		const int overhang = (is_bot && inset == 0 && local_t > 0.35f)
			? (1 + static_cast<int>((rh >> 20) % 2) + (local_t > 0.78f ? 1 : 0))
			: 0;

		for (int dx = 0; dx < run_len; ++dx) {
			const int px = tip_x - 1 - dx;
			if (px <= base_x + 1 || px >= w) continue;

			const bool is_bead = (dx == run_len - 1);
			const float u = static_cast<float>(dx) / static_cast<float>(std::max(1, run_len));
			const int y_sag = is_bot ? static_cast<int>(overhang * u * u) : 0;
			const int py = base_y + y_sag;

			if (py >= 0 && py < h) {
				const uint16_t col = is_bead ? wax_bright : ((dx < 2) ? wax_warm : (is_bot ? wax_mid : wax_bright));
				m_fb[static_cast<size_t>(py) * w + px] = col;
			}
			// Add thickness / rounded underside shadow to the wax rivulet
			if (is_bot) {
				const int py_shadow = py + 1;
				if (py_shadow >= 0 && py_shadow < h && (is_bead || (dx & 1) == 0 || local_t > 0.6f)) {
					m_fb[static_cast<size_t>(py_shadow) * w + px] = is_bead ? wax_mid : wax_shade;
				}
			} else if (is_bead && py + 1 < h) {
				m_fb[static_cast<size_t>(py + 1) * w + px] = wax_mid;
			}
		}
	}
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

	for (int py = fy0; py <= fy1; ++py) {
		uint16_t *row = m_fb.data() + static_cast<size_t>(py) * w;
		for (int px = std::max(0, fx0); px <= fx1; ++px) {
			const float dx = static_cast<float>(px - (wick_x + 3));
			const float u = dx / flame_len;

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

			if (u >= -0.12f && u <= 1.05f) {
				const float profile = (u < 0.0f)
					? (1.0f + u * 6.0f)
					: (1.0f - u) * (0.45f + 0.85f * sqrtf(std::max(0.0f, u)));
				const float half_h = std::max(0.45f, 3.6f * profile);
				const float dist = fabsf(dy) / half_h;
				if (dist <= 1.0f) {
					const float core = 1.0f - dist;
					if (u < 0.16f && dist < 0.55f) {
						row[px] = color565(180, 225, 255);
					} else if (core > 0.55f && u < 0.62f) {
						row[px] = color565(255, 250, 195);
					} else if (core > 0.28f && u < 0.82f) {
						row[px] = color565(255, 195, 35);
					} else {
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

	const int cy = h / 2;
	const int candle_r = std::max(5, std::min(8, h / 4));
	const int base_x = std::min(30, w / 4);
	const int full_tip_x = std::max(base_x + 24, w - 26);

	if (!m_decor_attempted) {
		m_decor_attempted = true;
		m_decor_png = std::make_unique<FlyingPng>(
			m_matrix,
			"/bitmaps/candle_decor.png",
			static_cast<int16_t>(base_x - 27),
			0, 0, 0, true, false, false
		);
	}

	std::fill(m_fb.begin(), m_fb.end(), color565(2, 5, 14));

	m_phase += static_cast<float>(m_flame_speed) * 0.035f;
	if (m_phase > 628.3185f) m_phase -= 628.3185f;

	const float burned_days = computeBurnedDays();
	const float remain_frac = std::max(0.0f, std::min(1.0f, 1.0f - (burned_days / 24.0f)));
	const int tip_x = base_x + static_cast<int>(roundf(remain_frac * static_cast<float>(full_tip_x - base_x)));

	// 1. Candle body + 24 day ticks
	drawCandleBody(base_x, tip_x, full_tip_x, cy, candle_r, w, h);

	// 2. Daily wax buildup running along sides (resets at 02:00 every night)
	drawWaxBuildup(base_x, tip_x, cy, candle_r, computeDailyMelt(), currentDaySeed(), w, h);

	// 3. Fallback brass cup if PNG is missing from LittleFS
	if (!m_decor_png || !m_decor_png->isValid()) {
		drawHolderFallback(base_x - 1, cy, candle_r, w, h);
	}

	// 4. Animated flame at the burning tip
	drawFlame(tip_x, cy, w, h);

	FastHub75::blitRgb565(m_matrix, m_fb.data());

	// 5. Flat PNG classical base decoration alpha-blended on top of base edge
	if (m_decor_png && m_decor_png->isValid()) {
		m_decor_png->render();
	}
}
