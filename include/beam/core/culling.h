#pragma once

#include "raylib.h"

// What a View3D sees, for the objects it shows to leave out the rest.
namespace beam::culling {

/// @brief Whether only what can be seen is to be drawn just now.
bool active();

/// @brief Whether a box in the world can be seen. True unless active().
bool visible(BoundingBox box);

/// @brief From now on see what these matrices show, or with `false`, all.
void begin(Matrix view, Matrix projection);
void end();

} // namespace beam::culling
