# Lets beam ask a Wayland compositor to choose the screen of a fullscreen window.
# GLFW always names one and offers no way to the window's xdg_toplevel, so its
# wl_window.c is changed: while _glfwBeamAnyOutput is set, it names none.
# Sets ${result} to whether the file has the change. Safe to run again.
function(beam_patch_glfw source result)
  set(${result} OFF PARENT_SCOPE)
  if (NOT EXISTS "${source}")
    return()
  endif()
  file(READ "${source}" text)
  if (NOT text MATCHES "_glfwBeamAnyOutput")
    set(before "static void acquireMonitorWayland(_GLFWwindow* window)")
    string(FIND "${text}" "${before}" found)
    if (found EQUAL -1)
      message(WARNING "beam: cannot patch ${source}; under Wayland a screen "
                      "is named even when none was asked for")
      return()
    endif()
    string(REPLACE "window->monitor->wl.output)" "beamOutput(window))" text "${text}")
    string(REPLACE "${before}" "__attribute__((visibility(\"default\"))) int _glfwBeamAnyOutput = 0;

static struct wl_output* beamOutput(const _GLFWwindow* window)
{
    return _glfwBeamAnyOutput ? NULL : window->monitor->wl.output;
}

${before}" text "${text}")
    file(WRITE "${source}" "${text}")
  endif()
  set(${result} ON PARENT_SCOPE)
endfunction()
