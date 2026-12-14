#pragma once

enum class Cmd { Status, Raw, SoilCheck, DhtWatch, Portal, Reboot, Help, Unknown };

Cmd parseCommand(const char* line);
