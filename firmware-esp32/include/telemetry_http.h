#pragma once

#include "types.h"

void telemetryHttpInit();
void telemetryPublishSnapshot(const TelemetrySnapshot& snap, bool urgentEmergency);
