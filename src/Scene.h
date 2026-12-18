#pragma once

#include <memory>
#include <utility>
#include <vector>
#include "effects/Effect.h"

enum class SceneId : uint8_t {
	Welcome = 0,	//Must be first
	SetupAp,
	Test,
	NewYearsMidnight,
	JanuaryDays,
	Aquatic,
	Halloween,
	SnowyDay,
	ChristmasEve,
	Birthday,
	NewYearsDay,
	ChristmasDays,
	NormalDays,
	Flames,
	WaterEffect,
	BumpMapEffect,
	ValentinesDay,
	Object3DEffect,
	WebUiQr,
	BorderTest,
	ScrollerTest,
	TestAnimatedPng,
	SDFTest,
	TrackmanTM5Beta,
	RaycasterEffect,
	TreeSliceEffect,
	StPatricksDay,
	Easter,
	CalendarScene,
	Autumn,
	IciclesScene,
	WarpSpaceScene,
	VoxelSpaceScene,
	AuroraScene,
	SnowCrystals,
	CalendarCandleScene,
	None	// Must be last
};

enum class SceneParamType : uint8_t {
	Text,
	Color,
	Font,
	Number,
	Select
};

struct SceneParam {
	String              key;
	String              label;
	SceneParamType      type;
	String              value;
	int32_t             min_val = 0;
	int32_t             max_val = 0;
	std::vector<String> options;
};

class Scene
{
public:
	Scene() = default;
	Scene(SceneId id, Adafruit_GFX& display, const std::vector<std::pair<String, String>>* scoped_overrides = nullptr)
		: m_id(id), m_display(&display), m_scoped_overrides(scoped_overrides) {}

	template<typename T, typename... Args>
	void add_effect(Args&&... args)
	{
		if (m_display) {
			m_effects.push_back(std::make_shared<T>(*m_display, std::forward<Args>(args)...));
		}
	}

	void render()
	{
		for (auto& effect : m_effects) {
			effect->render();
			yield();
		}
	}

	void clear()
	{
		m_effects.clear();
		m_params.clear();
	}

	SceneId id() const { return m_id; }
	const std::vector<SceneParam>& params() const { return m_params; }

	String   text(const char* label, const String& default_val);
	uint16_t color(const char* label, uint16_t default_rgb565);
	uint8_t  font(const char* label, uint8_t default_font);
	int32_t  number(const char* label, int32_t default_val, int32_t min_val, int32_t max_val);
	uint8_t  select(const char* label, uint8_t default_val, const std::vector<const char*>& options);

private:
	SceneId                                        m_id               = SceneId::None;
	Adafruit_GFX*                                  m_display          = nullptr;
	const std::vector<std::pair<String, String>>*  m_scoped_overrides = nullptr;
	std::vector<std::shared_ptr<Effect>>           m_effects;
	std::vector<SceneParam>                        m_params;
};

namespace Colors {
	constexpr uint16_t BLACK  = color565(0, 0, 0);
	constexpr uint16_t WHITE  = color565(255, 255, 255);
	constexpr uint16_t RED    = color565(255, 0, 0);
	constexpr uint16_t ORANGE = color565(255, 128, 0);
	constexpr uint16_t YELLOW = color565(255, 255, 0);
	constexpr uint16_t GREEN  = color565(0, 255, 0);
	constexpr uint16_t CYAN   = color565(0, 255, 255);
	constexpr uint16_t BLUE   = color565(0, 0, 255);
	constexpr uint16_t PURPLE = color565(255, 0, 255);
	constexpr uint16_t GREY   = color565(127, 127, 127);
}

namespace SceneParams {

void setOverride(SceneId id, const String& key, const String& value);
void clearOverrides(SceneId id);
void publishActive(SceneId id, const std::vector<SceneParam>& params);
bool getActive(SceneId expected_id, std::vector<SceneParam>& out_params);

String   rgb565ToHex(uint16_t color);
uint16_t hexToRgb565(const String& hex, uint16_t fallback);

} // namespace SceneParams
