// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Makes the card for a Series 5mx.
#pragma once
#include "pcdisk.h"

namespace drives {
// A CompactFlash card that DOS starts from, with these on it as well. freedos: the FreeDOS floppy (assets/freedos.img). filesMB: and a second part for files, as system/disks.cpp makes.
std::vector<uint8_t> psiren(const std::vector<uint8_t>& freedos, std::vector<pcdisk::File> more, int sizeMB, std::string& err, int filesMB = 0);
}
