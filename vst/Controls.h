// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Shared indexes across the plug-in and the compiled firmware boundary.
enum Control {
    KeyMode, Tonic, Scale, PlayStyle, Transpose, Voicing, Bass, BassStyle, Latch,
    Perform, Division, Pattern, StrumTime, Engine, DeviceControls,
    Quality = DeviceControls, Sixth, Seventh, MajorSeven, Ninth,
    InputMode, OutputMode, MonitorSound, Level, ControlCount
};
