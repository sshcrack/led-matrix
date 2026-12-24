#pragma once
#include "Print.h"

namespace SongScenes::Astra {
void expose(Print& frame, AudioKit::Buffer& output, float seconds);
}
