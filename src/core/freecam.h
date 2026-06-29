#pragma once
#include "types.h"

namespace Freecam {

struct CaptureMeta
{
  s32 move_x, move_y, move_z;
  s32 angle_x, angle_y, angle_z;
};

void NextFrame();

// Called in GTE.RTPS after rotating and translating, but before
// projecting.
void ApplyToVertex(s64& x, s64& y, s64& z);

// Returns the current freecam state for metadata export.
CaptureMeta GetCaptureMeta();

void DrawGuiWindow();

} // namespace Freecam
