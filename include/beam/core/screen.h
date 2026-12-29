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
 * @brief Draw the cameras that ask for it, see Camera3D::setFine(), at this many
 * lines instead of the virtual size's, in a picture of its own behind everything
 * else. So a world can be sharper than the text and boxes in front of it.
 *
 * Positions, the mouse and width()/height() stay in the small picture's pixels.
 * Whatever is drawn before the first of these cameras in a frame is lost behind
 * them. A frame without any is drawn as if this were off.
 *
 * @param lines Height in pixels, or 0 to draw everything at the virtual size.
 *   Without a virtual size it does nothing.
 */
void setFineHeight(int lines);

/**
 * @brief Scale the small picture up through `shader`. Without a virtual size it
 * does nothing.
 *
 * It runs once per pixel of the *window*; `textureSize(texture0, 0)` is the
 * size of the small picture.
 *
 * With a fine picture (setFineHeight()), a `uniform sampler2D fine` is that and
 * `uniform float fineDrawn` is 1 in frames that have one, else 0. The shader has
 * to put the two together, `texture0.rgb + fine.rgb * (1.0 - texture0.a)`, as
 * the small picture's colours are multiplied by its alpha already then.
 * @param keep Held for as long as the shader is in use.
 */
void setShader(Shader shader, std::shared_ptr<void> keep = nullptr);
void resetShader();

/// @brief Size of what is being drawn to: the virtual size if one is set, the
/// window's otherwise.
int width();
int height();

/// @brief Read back what has been drawn so far this frame, at width() by
/// height(), or as large as the fine picture in a frame that has one. Without the
/// shader, which runs after everything is drawn.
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
/// @brief Around the drawing of a camera that is setFine(). Everything goes to
/// the small picture as ever if there is no fine one.
void beginFine();
void endFine();
/// @brief How many pixels of the fine picture one of the small one is, between
/// beginFine() and endFine(); 1 if there is no fine picture.
float fineScale();
/// @brief Around drawing into a texture of one's own in the middle of a frame.
/// Not inside a camera.
void beginOffscreen(RenderTexture2D target);
void endOffscreen();
void endDraw();
/// @brief Forget everything set here. Before the window closes.
void shutdown();

} // namespace screen
} // namespace beam
