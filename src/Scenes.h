#pragma once

#include "Scene.h"
#include <Adafruit_GFX.h>
#include <ctime>
#include <utility>
#include <vector>

namespace Scenes {

void render(
	SceneId id,
	Adafruit_GFX& display,
	tm& current_time,
	const std::vector<std::pair<String, String>>* scoped_params = nullptr
);

} // namespace Scenes
