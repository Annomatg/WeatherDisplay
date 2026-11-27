#pragma once

#include <Arduino.h>
#include <vector>

#include "gif_encoder.h"

namespace gif_upload {

bool upload(const std::vector<uint8_t>& gif, uint8_t slot = 0);

}