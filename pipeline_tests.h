#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

class PipelineTests {
public:
	using Stage = std::pair<std::string, std::function<void()>>;

	static bool run(const std::vector<Stage>& stages);
};
