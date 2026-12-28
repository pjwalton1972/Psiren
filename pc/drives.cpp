// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#include "drives.h"

namespace drives {

static std::vector<uint8_t> text(const std::string& s) { return {s.begin(), s.end()}; }

std::vector<uint8_t> psiren(const std::vector<uint8_t>& freedos, std::vector<pcdisk::File> files, int sizeMB, std::string& err, int filesMB) {
    std::vector<pcdisk::File> from, start;
    if (!pcdisk::listFiles(freedos, from, true)) { err = "The FreeDOS disk is damaged"; return {}; }
    for (auto& f : from) if (f.path == "KERNEL.SYS" || f.path == "COMMAND.COM") files.push_back(f);
    files.push_back({"CONFIG.SYS", text("SWITCHES=/F\r\nVERSION=5.0\r\nLASTDRIVE=Z\r\nFILES=40\r\nBUFFERS=20\r\nSHELL=C:\\COMMAND.COM C:\\ /E:512 /P\r\n")});
    files.push_back({"AUTOEXEC.BAT", text("@ECHO OFF\r\nPROMPT $P$G\r\nPATH C:\\\r\nECHO DOS on a Psion Series 5mx, from Psiren\r\nECHO Menu and a number: F1 to F10. Menu and Enter: disks. Menu and Esc: home.\r\nECHO.\r\n")});
    std::vector<uint8_t> d = pcdisk::makeHardDisk(sizeMB, files, "PSIREN", err);
    if (d.empty() || !filesMB) return d;
    for (auto& f : files) if (f.path == "COMMAND.COM" || f.path == "CONFIG.SYS" || f.path == "AUTOEXEC.BAT") start.push_back(f);
    if (!pcdisk::addPart(d, filesMB, start, "FILES", err)) return {};
    return d;
}

}
