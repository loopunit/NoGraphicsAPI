#include "example_support.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_wayland.h>
#include <wayland-client-protocol.h>
#include <wayland-client.h>
#include <xdg-decoration-client-header.h>
#include <xdg-shell-client-header.h>

#define CHECK_WL_RESULT(_expr)                                                                                                                                 \
    if (!(_expr))                                                                                                                                              \
    {                                                                                                                                                          \
        printf("Error executing %s.", #_expr);                                                                                                                 \
    }

/* SDL time constants */

/**
 * Number of milliseconds in a second.
 *
 * This is always 1000.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_MS_PER_SECOND 1000

/**
 * Number of microseconds in a second.
 *
 * This is always 1000000.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_US_PER_SECOND 1000000

/**
 * Number of nanoseconds in a second.
 *
 * This is always 1000000000.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_NS_PER_SECOND 1000000000LL

/**
 * Number of nanoseconds in a millisecond.
 *
 * This is always 1000000.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_NS_PER_MS 1000000

/**
 * Number of nanoseconds in a microsecond.
 *
 * This is always 1000.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_NS_PER_US 1000

/**
 * Convert seconds to nanoseconds.
 *
 * This only converts whole numbers, not fractional seconds.
 *
 * \param S the number of seconds to convert.
 * \returns S, expressed in nanoseconds.
 *
 * \threadsafety It is safe to call this macro from any thread.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_SECONDS_TO_NS(S) (((uint64)(S)) * SDL_NS_PER_SECOND)

/**
 * Convert nanoseconds to seconds.
 *
 * This performs a division, so the results can be dramatically different if
 * `NS` is an integer or floating point value.
 *
 * \param NS the number of nanoseconds to convert.
 * \returns NS, expressed in seconds.
 *
 * \threadsafety It is safe to call this macro from any thread.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_NS_TO_SECONDS(NS) ((NS) / SDL_NS_PER_SECOND)

/**
 * Convert milliseconds to nanoseconds.
 *
 * This only converts whole numbers, not fractional milliseconds.
 *
 * \param MS the number of milliseconds to convert.
 * \returns MS, expressed in nanoseconds.
 *
 * \threadsafety It is safe to call this macro from any thread.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_MS_TO_NS(MS) (((uint64)(MS)) * SDL_NS_PER_MS)

/**
 * Convert nanoseconds to milliseconds.
 *
 * This performs a division, so the results can be dramatically different if
 * `NS` is an integer or floating point value.
 *
 * \param NS the number of nanoseconds to convert.
 * \returns NS, expressed in milliseconds.
 *
 * \threadsafety It is safe to call this macro from any thread.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_NS_TO_MS(NS) ((NS) / SDL_NS_PER_MS)

/**
 * Convert microseconds to nanoseconds.
 *
 * This only converts whole numbers, not fractional microseconds.
 *
 * \param US the number of microseconds to convert.
 * \returns US, expressed in nanoseconds.
 *
 * \threadsafety It is safe to call this macro from any thread.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_US_TO_NS(US) (((uint64)(US)) * SDL_NS_PER_US)

/**
 * Convert nanoseconds to microseconds.
 *
 * This performs a division, so the results can be dramatically different if
 * `NS` is an integer or floating point value.
 *
 * \param NS the number of nanoseconds to convert.
 * \returns NS, expressed in microseconds.
 *
 * \threadsafety It is safe to call this macro from any thread.
 *
 * \since This macro is available since SDL 3.2.0.
 */
#define SDL_NS_TO_US(NS) ((NS) / SDL_NS_PER_US)

double example_time_seconds() noexcept
{
    timespec tp;
    clock_gettime(CLOCK_MONOTONIC, &tp);
    return double(tp.tv_sec) + (double(tp.tv_nsec) / double(SDL_NS_PER_SECOND));
}

namespace
{
    static int quit = 0;
    static int readyToResize = 0;
    static int resize = 0;
    static int newWidth = 0;
    static int newHeight = 0;
    static VkFormat format = VK_FORMAT_UNDEFINED;
    static uint32_t width = 1600;
    static uint32_t height = 900;

    static wl_display* display = nullptr;
    static wl_registry* registry = nullptr;
    static wl_compositor* compositor = nullptr;
    static wl_surface* surface = nullptr;
    static xdg_wm_base* shell = nullptr;
    static xdg_surface* shellSurface = nullptr;
    static xdg_toplevel* toplevel = nullptr;
    static zxdg_decoration_manager_v1* deco_manager = nullptr;
    static zxdg_toplevel_decoration_v1* toplevel_deco = nullptr;
    static uint32_t deco_mode; // ZXDG_TOPLEVEL_DECORATION_V1_MODE_*

    static void handleRegistry(void* data, struct wl_registry* registry, uint32_t name, const char* interface, uint32_t version);

    static const struct wl_registry_listener registryListener = { .global = handleRegistry };

    static void handleShellPing(void* data, struct xdg_wm_base* shell, uint32_t serial)
    {
        xdg_wm_base_pong(shell, serial);
    }

    static const struct xdg_wm_base_listener shellListener = { .ping = handleShellPing };

    static void handleShellSurfaceConfigure(void* data, struct xdg_surface* shellSurface, uint32_t serial)
    {
        xdg_surface_ack_configure(shellSurface, serial);

        if (resize)
        {
            readyToResize = 1;
        }
    }

    static const struct xdg_surface_listener shellSurfaceListener = { .configure = handleShellSurfaceConfigure };

    static void handleToplevelConfigure(void* data, struct xdg_toplevel* toplevel, int32_t width, int32_t height, struct wl_array* states)
    {
        if (width != 0 && height != 0)
        {
            resize = 1;
            newWidth = width;
            newHeight = height;
        }
    }

    static void handleToplevelClose(void* data, struct xdg_toplevel* toplevel)
    {
        quit = 1;
    }

    static const struct xdg_toplevel_listener toplevelListener = { .configure = handleToplevelConfigure, .close = handleToplevelClose };

    static void handleRegistry(void* data, struct wl_registry* registry, uint32_t name, const char* interface, uint32_t version)
    {
        if (strcmp(interface, wl_compositor_interface.name) == 0)
        {
            CHECK_WL_RESULT(compositor = (wl_compositor*)wl_registry_bind(registry, name, &wl_compositor_interface, 1));
        }
        else if (strcmp(interface, xdg_wm_base_interface.name) == 0)
        {
            CHECK_WL_RESULT(shell = (xdg_wm_base*)wl_registry_bind(registry, name, &xdg_wm_base_interface, 1));
            xdg_wm_base_add_listener(shell, &shellListener, NULL);
        }
        else if (strcmp(interface, zxdg_decoration_manager_v1_interface.name) == 0)
        {
            deco_manager = (zxdg_decoration_manager_v1*)wl_registry_bind(registry, name, &zxdg_decoration_manager_v1_interface, 1);
        }
    }

    static void deco_handle_configure(void* data, struct zxdg_toplevel_decoration_v1* deco, uint32_t mode)
    {
        deco_mode = mode; // client_side (1) or server_side (2)
    }

    static const struct zxdg_toplevel_decoration_v1_listener deco_listener = {
        .configure = deco_handle_configure,
    };
} // namespace

void* open_example_window(const char* title, uint32 desired_width, uint32 desired_height) noexcept
{
    width = newWidth = desired_width;
    height = newHeight = desired_height;

    CHECK_WL_RESULT(display = wl_display_connect(NULL));

    CHECK_WL_RESULT(registry = wl_display_get_registry(display));
    wl_registry_add_listener(registry, &registryListener, NULL);
    wl_display_roundtrip(display);

    CHECK_WL_RESULT(surface = wl_compositor_create_surface(compositor));

    CHECK_WL_RESULT(shellSurface = xdg_wm_base_get_xdg_surface(shell, surface));
    xdg_surface_add_listener(shellSurface, &shellSurfaceListener, NULL);

    CHECK_WL_RESULT(toplevel = xdg_surface_get_toplevel(shellSurface));
    xdg_toplevel_add_listener(toplevel, &toplevelListener, NULL);

    if (deco_manager)
    {
        toplevel_deco = zxdg_decoration_manager_v1_get_toplevel_decoration(deco_manager, toplevel);
        zxdg_toplevel_decoration_v1_add_listener(toplevel_deco, &deco_listener, nullptr);
    }

    xdg_toplevel_set_title(toplevel, title);
    xdg_toplevel_set_app_id(toplevel, title);

    if (deco_manager)
    {
        // Request server-side borders if the compositor supports them
        zxdg_toplevel_decoration_v1_set_mode(toplevel_deco, ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
    }

    wl_surface_commit(surface);
    wl_display_roundtrip(display);
    wl_surface_commit(surface);

    return surface;
}

void* get_example_window(void* window)
{
    return surface;
}

void* get_example_display(void* window)
{
    return display;
}

gpu::uint32x2 get_example_window_size(void* window)
{
    return { width, height };
}

bool pump_example_window(void* window) noexcept
{
    if (quit)
    {
        return false;
    }

    if (readyToResize && resize)
    {
        width = newWidth;
        height = newHeight;
        readyToResize = 0;
        resize = 0;

        // wl_surface_commit(surface);
    }

    wl_display_roundtrip(display);

    return true;
}

void close_example_window(void*& window) noexcept
{
    xdg_toplevel_destroy(toplevel);
    xdg_surface_destroy(shellSurface);
    wl_surface_destroy(surface);
    xdg_wm_base_destroy(shell);
    wl_compositor_destroy(compositor);
    wl_registry_destroy(registry);
    wl_display_disconnect(display);
}
