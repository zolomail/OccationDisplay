#include "Scene.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace {

SemaphoreHandle_t s_mutex = nullptr;

SceneId                                s_override_id = SceneId::None;
std::vector<std::pair<String, String>> s_overrides;

SceneId                 s_active_id = SceneId::None;
std::vector<SceneParam> s_active_params;

void ensureMutex()
{
	if (!s_mutex) {
		s_mutex = xSemaphoreCreateMutex();
	}
}

String makeKey(const char* label)
{
	String key;
	key.reserve(strlen(label));
	for (const char* p = label; *p; ++p) {
		const unsigned char c = static_cast<unsigned char>(*p);
		if (c == ' ') {
			key += '_';
		} else {
			key += static_cast<char>(tolower(c));
		}
	}
	return key;
}

bool getOverride(SceneId id, const std::vector<std::pair<String, String>>* scoped_overrides, const String& key, String& out_val)
{
	if (scoped_overrides) {
		for (const auto& kv : *scoped_overrides) {
			if (kv.first == key) {
				out_val = kv.second;
				return true;
			}
		}
		return false;
	}
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	if (id == s_override_id) {
		for (const auto& kv : s_overrides) {
			if (kv.first == key) {
				out_val = kv.second;
				xSemaphoreGive(s_mutex);
				return true;
			}
		}
	}
	xSemaphoreGive(s_mutex);
	return false;
}

bool resolveOverride(
	SceneId id,
	const std::vector<std::pair<String, String>>* scoped_overrides,
	const char* label,
	String& out_key,
	String& out_val)
{
	out_key = makeKey(label);
	return getOverride(id, scoped_overrides, out_key, out_val);
}

} // namespace

String Scene::text(const char* label, const String& default_val)
{
	String key, val = default_val;
	resolveOverride(m_id, m_scoped_overrides, label, key, val);
	m_params.push_back({ key, label, SceneParamType::Text, val, 0, 0, {} });
	return val;
}

uint16_t Scene::color(const char* label, uint16_t default_rgb565)
{
	String key, ov;
	const uint16_t c = resolveOverride(m_id, m_scoped_overrides, label, key, ov)
		? SceneParams::hexToRgb565(ov, default_rgb565)
		: default_rgb565;
	m_params.push_back({ key, label, SceneParamType::Color, SceneParams::rgb565ToHex(c), 0, 0, {} });
	return c;
}

uint8_t Scene::font(const char* label, uint8_t default_font)
{
	String key, ov;
	long f = resolveOverride(m_id, m_scoped_overrides, label, key, ov)
		? ov.toInt()
		: static_cast<long>(default_font);
	constexpr long max_font = static_cast<long>(INTER_MEDIUM_BOLD_16_FONT);
	if (f < 0L) f = 0L;
	if (f > max_font) f = max_font;
	m_params.push_back({ key, label, SceneParamType::Font, String(f), 0, max_font, {} });
	return static_cast<uint8_t>(f);
}

int32_t Scene::number(const char* label, int32_t default_val, int32_t min_val, int32_t max_val)
{
	String key, ov;
	int32_t v = resolveOverride(m_id, m_scoped_overrides, label, key, ov)
		? static_cast<int32_t>(ov.toInt())
		: default_val;
	if (v < min_val) v = min_val;
	if (v > max_val) v = max_val;
	m_params.push_back({ key, label, SceneParamType::Number, String(v), min_val, max_val, {} });
	return v;
}

uint8_t Scene::select(const char* label, uint8_t default_val, const std::vector<const char*>& options)
{
	String key, ov;
	long v = resolveOverride(m_id, m_scoped_overrides, label, key, ov)
		? ov.toInt()
		: static_cast<long>(default_val);
	const long max_idx = options.empty() ? 0L : static_cast<long>(options.size() - 1);
	if (v < 0L) v = 0L;
	if (v > max_idx) v = max_idx;

	SceneParam p{ key, label, SceneParamType::Select, String(v), 0, max_idx, {} };
	p.options.reserve(options.size());
	for (const char* opt : options) {
		p.options.emplace_back(opt);
	}
	m_params.push_back(std::move(p));
	return static_cast<uint8_t>(v);
}

namespace SceneParams {

void setOverride(SceneId id, const String& key, const String& value)
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	if (id != s_override_id) {
		s_override_id = id;
		s_overrides.clear();
	}
	for (auto& kv : s_overrides) {
		if (kv.first == key) {
			kv.second = value;
			xSemaphoreGive(s_mutex);
			return;
		}
	}
	s_overrides.emplace_back(key, value);
	xSemaphoreGive(s_mutex);
}

void clearOverrides(SceneId id)
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	if (id == s_override_id) {
		s_overrides.clear();
	}
	xSemaphoreGive(s_mutex);
}

void publishActive(SceneId id, const std::vector<SceneParam>& params)
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	s_active_id     = id;
	s_active_params = params;
	xSemaphoreGive(s_mutex);
}

bool getActive(SceneId expected_id, std::vector<SceneParam>& out_params)
{
	ensureMutex();
	xSemaphoreTake(s_mutex, portMAX_DELAY);
	if (s_active_id != expected_id) {
		xSemaphoreGive(s_mutex);
		return false;
	}
	out_params = s_active_params;
	xSemaphoreGive(s_mutex);
	return true;
}

String rgb565ToHex(uint16_t color)
{
	const uint8_t r5 = (color >> 11) & 0x1F;
	const uint8_t g6 = (color >> 5) & 0x3F;
	const uint8_t b5 = color & 0x1F;
	const uint8_t r  = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
	const uint8_t g  = static_cast<uint8_t>((g6 << 2) | (g6 >> 4));
	const uint8_t b  = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
	char buf[8];
	snprintf(buf, sizeof(buf), "#%02x%02x%02x", r, g, b);
	return String(buf);
}

uint16_t hexToRgb565(const String& hex, uint16_t fallback)
{
	const char* s = hex.c_str();
	if (s[0] == '#') ++s;
	if (strlen(s) != 6) return fallback;
	char* end = nullptr;
	const unsigned long val = strtoul(s, &end, 16);
	if (end != s + 6) return fallback;
	const uint8_t r = static_cast<uint8_t>((val >> 16) & 0xFF);
	const uint8_t g = static_cast<uint8_t>((val >> 8) & 0xFF);
	const uint8_t b = static_cast<uint8_t>(val & 0xFF);
	return color565(r, g, b);
}

} // namespace SceneParams
