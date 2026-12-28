#pragma once

#include "raylib.h"
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace beam {

/**
 * @brief The window's picture and mouse: drawing at a low resolution, looking
 * around with a captured mouse, screenshots.
 *
 * Global because raylib's window is. Games go through Manager; App calls the
 * frame functions at the bottom.
 */
namespace screen {

/**
 * @brief Draw every frame at a fixed small size and scale it up to the window,
 * without smoothing.
 *
 * From then on the whole engine works in the small picture's pixels: node
 * positions, the mouse position and width()/height().
 *
 * @param width Width in pixels, with black bars where the window has another
 *   shape; or 0 to follow the shape of the window, which leaves no bars.
 * @param height Height in pixels, or 0 to draw straight to the window again.
 */
void setVirtualSize(int width, int height);

/**
 * @brief Scale the small picture up through `shader`. Without a virtual size it
 * does nothing.
 *
 * It runs once per pixel of the *window*; `textureSize(texture0, 0)` is the
 * size of the small picture.
 * @param keep Held for as long as the shader is in use.
 */
void setShader(Shader shader, std::shared_ptr<void> keep = nullptr);
void resetShader();

/// @brief Size of what is being drawn to: the virtual size if one is set, the
/// window's otherwise.
int width();
int height();

/// @brief Read back what has been drawn so far this frame, at width() by
/// height(). Without the shader, which runs after everything is drawn.
Image capture();

/// @brief Save the next finished frame as the window shows it, with everything
/// drawn on it. The format follows the file extension.
void saveScreenshot(const std::string &path);

/**
 * @brief Hide the mouse pointer and keep it in the window, so that it can be
 * moved without end. Read it with mouseDelta().
 */
void setMouseCaptured(bool captured);
bool isMouseCaptured();

/// @brief How far the mouse moved since the last frame, in window pixels
/// whatever the virtual size, so that aiming feels the same at any of them.
/// Zero while the window is not focused, and for the jump raylib reports when
/// the mouse is captured or the focus returns.
Vector2 mouseDelta();

/// @brief Limit the frames per second from now on; 0 is no limit.
void setTargetFPS(int fps);

/// @brief The monitors' names; the index is what setMonitor() takes.
std::vector<std::string> monitorNames();

/**
 * @brief Choose the monitor that borderless and fullscreen windows cover.
 *
 * A window that is one now moves at once. A windowed one is moved where the
 * system allows it, and the choice applies to what comes later.
 *
 * Without a choice (the default, and for an index there is no monitor for):
 * under X11 the monitor the mouse is on and elsewhere the primary one at the
 * start, later the one the window is on. Under Wayland, where a program cannot
 * know either, the compositor chooses.
 *
 * With an installed raylib instead of the one beam builds, borderless covers
 * what raylib picks.
 */
void setMonitor(std::optional<int> monitor);

/// @brief Cover the monitor with a window without borders, or go back.
void setBorderless(bool borderless);
bool isBorderless();
/// @brief Take the monitor over (exclusive fullscreen), or go back.
void setFullscreen(bool fullscreen);
bool isFullscreen();

/// @brief The graphics card, its vendor and the OpenGL version, as the driver
/// words them, for logs and crash reports. Empty without a window.
std::string graphicsCardName();
std::string graphicsVendor();
std::string openGLVersion();

// -- for App --

/// @brief Follow the window's size and focus. Before the frame's update.
void beginFrame();
/// @brief Around the frame's drawing, inside BeginDrawing/EndDrawing.
void beginDraw(Color background);
void endDraw();
/// @brief Forget everything set here. Before the window closes.
void shutdown();

} // namespace screen
} // namespace beam
