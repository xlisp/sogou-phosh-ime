#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include <gio/gio.h>
#include <wayland-client.h>

struct zwp_input_method_manager_v2;
struct zwp_input_method_v2;
struct zwp_virtual_keyboard_manager_v1;
struct zwp_virtual_keyboard_v1;

namespace sogou_ime {

enum ModMask : uint32_t {
    MOD_NONE  = 0,
    MOD_SHIFT = 1u << 0,
    MOD_CTRL  = 1u << 2,
    MOD_ALT   = 1u << 3,
};

enum class HapticKind {
    KeyPress,
    KeyTick,
};

class WaylandBridge {
public:
    using ActiveCallback = std::function<void(bool active)>;
    using VisibleRequestCallback = std::function<void(bool visible)>;

    WaylandBridge();
    ~WaylandBridge();

    WaylandBridge(const WaylandBridge&) = delete;
    WaylandBridge& operator=(const WaylandBridge&) = delete;

    // Must be called after gtk_init() on a Wayland session
    bool init(ActiveCallback on_im_active, VisibleRequestCallback on_dbus_visible);

    // Update DBus Visible property so Phosh bottom bar reflects keyboard state
    void notifyVisibleChanged(bool visible);

    // Text & key output
    bool isImActive() const { return im_active_; }
    void setPreedit(const std::string& text);
    void clearPreedit();
    void commitText(const std::string& utf8_text);
    void sendKey(uint32_t evdev_keycode, uint32_t mods = MOD_NONE);
    void sendAsciiChar(char ch, uint32_t extra_mods = MOD_NONE);
    void triggerHaptic(HapticKind kind = HapticKind::KeyPress);

private:
    // Wayland callbacks
    static void handleGlobal(void* data, wl_registry* reg, uint32_t name,
                             const char* interface, uint32_t version);
    static void handleGlobalRemove(void* data, wl_registry* reg, uint32_t name);

    static void handleImActivate(void* data, zwp_input_method_v2* im);
    static void handleImDeactivate(void* data, zwp_input_method_v2* im);
    static void handleImSurrounding(void* data, zwp_input_method_v2* im,
                                    const char* text, uint32_t cursor, uint32_t anchor);
    static void handleImTextChangeCause(void* data, zwp_input_method_v2* im, uint32_t cause);
    static void handleImContentType(void* data, zwp_input_method_v2* im,
                                    uint32_t hint, uint32_t purpose);
    static void handleImDone(void* data, zwp_input_method_v2* im);
    static void handleImUnavailable(void* data, zwp_input_method_v2* im);

    bool setupVirtualKeyboardKeymap();

    // DBus callbacks (sm.puri.OSK0)
    void setupDbus();
    static void onBusAcquired(GDBusConnection* conn, const gchar* name, gpointer user_data);
    static void onNameLost(GDBusConnection* conn, const gchar* name, gpointer user_data);
    static void handleMethodCall(GDBusConnection* conn, const gchar* sender,
                                 const gchar* object_path, const gchar* interface_name,
                                 const gchar* method_name, GVariant* parameters,
                                 GDBusMethodInvocation* invocation, gpointer user_data);
    static GVariant* handleGetProperty(GDBusConnection* conn, const gchar* sender,
                                       const gchar* object_path, const gchar* interface_name,
                                       const gchar* property_name, GError** error,
                                       gpointer user_data);

    wl_display* display_ = nullptr;
    wl_registry* registry_ = nullptr;
    wl_seat* seat_ = nullptr;

    zwp_input_method_manager_v2* im_mgr_ = nullptr;
    zwp_input_method_v2* im_ = nullptr;
    zwp_virtual_keyboard_manager_v1* vk_mgr_ = nullptr;
    zwp_virtual_keyboard_v1* vk_ = nullptr;

    bool pending_active_ = false;
    bool im_active_ = false;
    uint32_t im_serial_ = 0;
    std::string last_sent_preedit_;

    bool dbus_visible_ = false;
    guint dbus_owner_id_ = 0;
    guint dbus_reg_id_ = 0;
    GDBusConnection* dbus_conn_ = nullptr;
    GDBusConnection* haptic_conn_ = nullptr;
    GDBusNodeInfo* dbus_node_info_ = nullptr;
    uint64_t last_haptic_ms_ = 0;

    ActiveCallback on_im_active_;
    VisibleRequestCallback on_dbus_visible_;
};

} // namespace sogou_ime
