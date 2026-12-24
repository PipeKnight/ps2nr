#pragma once

#include "Config.h"

#include <string>
#include <vector>

// The runner sets these with ps2::gs::pcsx2::set_game.
namespace VMManager
{
	bool HasValidVM();
	std::string GetDiscSerial();
	u32 GetDiscCRC();
	std::string GetTitle(bool prefer_en);

	namespace Internal
	{
		const std::vector<u32>& GetSoftwareRendererProcessorList();
	}
} // namespace VMManager
