#pragma once

#include "common/Pcsx2Defs.h"
#include "common/Assertions.h"

#include <memory>
#include <string>
#include <vector>

enum class FreezeAction { Load, Save, Size };

struct freezeData
{
	int size;
	u8* data;
};
