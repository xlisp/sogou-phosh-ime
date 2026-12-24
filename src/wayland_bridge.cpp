#include "wayland_bridge.hpp"

#include "input-method-unstable-v2-client-protocol.h"
#include "virtual-keyboard-unstable-v1-client-protocol.h"

#include <gdk/gdk.h>
#include <gdk/gdkwayland.h>
#include <gtk/gtk.h>
#include <linux/input-event-codes.h>
#include <sys/mman.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>

#include <cstring>
#include <ctime>
#include <iostream>

namespace sogou_ime {

namespace {

uint64_t nowMs64() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000ULL + static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL;
}

uint32_t nowMs() {
    return static_cast<uint32_t>(nowMs64());
}

const char* kOskDbusXml = R"XML(
<node>
  <interface name="sm.puri.OSK0">
    <method name="SetVisible">
      <arg name="visible" type="b" direction="in"/>
    </method>
    <property name="Visible" type="b" access="read"/>
  </interface>
</node>
)XML";

struct AsciiMap {
    uint32_t keycode;
    bool shift;
};

bool mapAsciiToEvdev(char ch, AsciiMap& out) {
    if (ch >= 'a' && ch <= 'z') {
        static const uint32_t kLower[26] = {
            KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I,
            KEY_J, KEY_K, KEY_L, KEY_M, KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R,
            KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z
        };
        out = {kLower[ch - 'a'], false};
        return true;
    }
    if (ch >= 'A' && ch <= 'Z') {
        static const uint32_t kUpper[26] = {
            KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I,
            KEY_J, KEY_K, KEY_L, KEY_M, KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R,
            KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z
        };
        out = {kUpper[ch - 'A'], true};
        return true;
    }
    if (ch >= '1' && ch <= '9') {
        out = {static_cast<uint32_t>(KEY_1 + (ch - '1')), false};
        return true;
    }
    switch (ch) {
        case '0': out = {KEY_0, false}; return true;
        case ' ': out = {KEY_SPACE, false}; return true;
        case '\n': case '\r': out = {KEY_ENTER, false}; return true;
        case '\t': out = {KEY_TAB, false}; return true;
        case '-': out = {KEY_MINUS, false}; return true;
        case '_': out = {KEY_MINUS, true}; return true;
        case '=': out = {KEY_EQUAL, false}; return true;
        case '+': out = {KEY_EQUAL, true}; return true;
        case '[': out = {KEY_LEFTBRACE, false}; return true;
        case '{': out = {KEY_LEFTBRACE, true}; return true;
        case ']': out = {KEY_RIGHTBRACE, false}; return true;
        case '}': out = {KEY_RIGHTBRACE, true}; return true;
        case '\\': out = {KEY_BACKSLASH, false}; return true;
        case '|': out = {KEY_BACKSLASH, true}; return true;
        case ';': out = {KEY_SEMICOLON, false}; return true;
        case ':': out = {KEY_SEMICOLON, true}; return true;
        case '\'': out = {KEY_APOSTROPHE, false}; return true;
        case '"': out = {KEY_APOSTROPHE, true}; return true;
        case '`': out = {KEY_GRAVE, false}; return true;
        case '~': out = {KEY_GRAVE, true}; return true;
        case ',': out = {KEY_COMMA, false}; return true;
        case '<': out = {KEY_COMMA, true}; return true;
        case '.': out = {KEY_DOT, false}; return true;
        case '>': out = {KEY_DOT, true}; return true;
        case '/': out = {KEY_SLASH, false}; return true;
        case '?': out = {KEY_SLASH, true}; return true;
        case '!': out = {KEY_1, true}; return true;
        case '@': out = {KEY_2, true}; return true;
        case '#': out = {KEY_3, true}; return true;
        case '$': out = {KEY_4, true}; return true;
        case '%': out = {KEY_5, true}; return true;
        case '^': out = {KEY_6, true}; return true;
        case '&': out = {KEY_7, true}; return true;
        case '*': out = {KEY_8, true}; return true;
        case '(': out = {KEY_9, true}; return true;
        case ')': out = {KEY_0, true}; return true;
        default: return false;
    }
}

bool isPureAscii(const std::string& s) {
    for (unsigned char c : s) {
        if (c >= 0x80) return false;
    }
    return true;
}

} // namespace

WaylandBridge::WaylandBridge() = default;

WaylandBridge::~WaylandBridge() {
    if (dbus_reg_id_ && dbus_conn_) {
        g_dbus_connection_unregister_object(dbus_conn_, dbus_reg_id_);
    }
    if (dbus_owner_id_) {
        g_bus_unown_name(dbus_owner_id_);
    }
    if (dbus_node_info_) {
        g_dbus_node_info_unref(dbus_node_info_);
    }
    if (haptic_conn_) {
        g_object_unref(haptic_conn_);
    }
    if (im_) zwp_input_method_v2_destroy(im_);
    if (vk_) zwp_virtual_keyboard_v1_destroy(vk_);
    if (im_mgr_) zwp_input_method_manager_v2_destroy(im_mgr_);
    if (vk_mgr_) zwp_virtual_keyboard_manager_v1_destroy(vk_mgr_);
    if (seat_) wl_seat_destroy(seat_);
    if (registry_) wl_registry_destroy(registry_);
}

bool WaylandBridge::init(ActiveCallback on_im_active, VisibleRequestCallback on_dbus_visible) {
    on_im_active_ = std::move(on_im_active);
    on_dbus_visible_ = std::move(on_dbus_visible);

    GdkDisplay* gdk_disp = gdk_display_get_default();
    if (!gdk_disp || !GDK_IS_WAYLAND_DISPLAY(gdk_disp)) {
        std::cerr << "[WaylandBridge] Not running on a Wayland display\n";
        return false;
    }

    display_ = gdk_wayland_display_get_wl_display(gdk_disp);
    if (!display_) {
        std::cerr << "[WaylandBridge] Failed to get wl_display\n";
        return false;
    }

    static const wl_registry_listener kRegListener = {
        .global = handleGlobal,
        .global_remove = handleGlobalRemove,
    };

    registry_ = wl_display_get_registry(display_);
    wl_registry_add_listener(registry_, &kRegListener, this);
    wl_display_roundtrip(display_);

    if (!seat_) {
        std::cerr << "[WaylandBridge] No wl_seat found\n";
        return false;
    }

    if (im_mgr_) {
        static const zwp_input_method_v2_listener kImListener = {
            .activate = handleImActivate,
            .deactivate = handleImDeactivate,
            .surrounding_text = handleImSurrounding,
            .text_change_cause = handleImTextChangeCause,
            .content_type = handleImContentType,
            .done = handleImDone,
            .unavailable = handleImUnavailable,
        };
        im_ = zwp_input_method_manager_v2_get_input_method(im_mgr_, seat_);
        zwp_input_method_v2_add_listener(im_, &kImListener, this);
    } else {
        std::cerr << "[WaylandBridge] Warning: zwp_input_method_manager_v2 not available\n";
    }

    if (vk_mgr_) {
        vk_ = zwp_virtual_keyboard_manager_v1_create_virtual_keyboard(vk_mgr_, seat_);
        if (vk_) {
            setupVirtualKeyboardKeymap();
        }
    } else {
        std::cerr << "[WaylandBridge] Warning: zwp_virtual_keyboard_manager_v1 not available\n";
    }

    wl_display_roundtrip(display_);
    setupDbus();
    return true;
}

void WaylandBridge::handleGlobal(void* data, wl_registry* reg, uint32_t name,
                                 const char* interface, uint32_t version) {
    auto* self = static_cast<WaylandBridge*>(data);
    if (std::strcmp(interface, wl_seat_interface.name) == 0 && !self->seat_) {
        self->seat_ = static_cast<wl_seat*>(
            wl_registry_bind(reg, name, &wl_seat_interface, std::min<uint32_t>(version, 5)));
    } else if (std::strcmp(interface, zwp_input_method_manager_v2_interface.name) == 0) {
        self->im_mgr_ = static_cast<zwp_input_method_manager_v2*>(
            wl_registry_bind(reg, name, &zwp_input_method_manager_v2_interface, 1));
    } else if (std::strcmp(interface, zwp_virtual_keyboard_manager_v1_interface.name) == 0) {
        self->vk_mgr_ = static_cast<zwp_virtual_keyboard_manager_v1*>(
            wl_registry_bind(reg, name, &zwp_virtual_keyboard_manager_v1_interface, 1));
    }
}

void WaylandBridge::handleGlobalRemove(void*, wl_registry*, uint32_t) {}

void WaylandBridge::handleImActivate(void* data, zwp_input_method_v2*) {
    auto* self = static_cast<WaylandBridge*>(data);
    self->pending_active_ = true;
}

void WaylandBridge::handleImDeactivate(void* data, zwp_input_method_v2*) {
    auto* self = static_cast<WaylandBridge*>(data);
    self->pending_active_ = false;
}

void WaylandBridge::handleImSurrounding(void*, zwp_input_method_v2*,
                                        const char*, uint32_t, uint32_t) {}

void WaylandBridge::handleImTextChangeCause(void*, zwp_input_method_v2*, uint32_t) {}

void WaylandBridge::handleImContentType(void*, zwp_input_method_v2*, uint32_t, uint32_t) {}

void WaylandBridge::handleImDone(void* data, zwp_input_method_v2*) {
    auto* self = static_cast<WaylandBridge*>(data);
    ++self->im_serial_;
    bool changed = (self->im_active_ != self->pending_active_);
    self->im_active_ = self->pending_active_;
    if (changed) {
        self->last_sent_preedit_.clear();
        if (self->on_im_active_) {
            self->on_im_active_(self->im_active_);
        }
    }
}

void WaylandBridge::handleImUnavailable(void* data, zwp_input_method_v2*) {
    auto* self = static_cast<WaylandBridge*>(data);
    std::cerr << "[WaylandBridge] zwp_input_method_v2 became unavailable (another OSK took it)\n";
    self->im_active_ = false;
    self->pending_active_ = false;
    if (self->im_) {
        zwp_input_method_v2_destroy(self->im_);
        self->im_ = nullptr;
    }
}

bool WaylandBridge::setupVirtualKeyboardKeymap() {
    xkb_context* ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if (!ctx) return false;

    xkb_rule_names names = {};
    names.rules = "evdev";
    names.model = "pc105";
    names.layout = "us";

    xkb_keymap* keymap = xkb_keymap_new_from_names(ctx, &names, XKB_KEYMAP_COMPILE_NO_FLAGS);
    if (!keymap) {
        xkb_context_unref(ctx);
        return false;
    }

    char* keymap_str = xkb_keymap_get_as_string(keymap, XKB_KEYMAP_FORMAT_TEXT_V1);
    xkb_keymap_unref(keymap);
    xkb_context_unref(ctx);
    if (!keymap_str) return false;

    size_t len = std::strlen(keymap_str) + 1;
    int fd = memfd_create("sogou-phosh-keymap", MFD_CLOEXEC);
    if (fd < 0) {
        free(keymap_str);
        return false;
    }

    if (ftruncate(fd, static_cast<off_t>(len)) == 0) {
        ssize_t written = write(fd, keymap_str, len);
        (void)written;
        zwp_virtual_keyboard_v1_keymap(vk_, WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1, fd,
                                       static_cast<uint32_t>(len));
        wl_display_flush(display_);
    }

    close(fd);
    free(keymap_str);
    return true;
}

void WaylandBridge::setPreedit(const std::string& text) {
    if (!im_ || !im_active_) return;
    if (text.empty()) {
        clearPreedit();
        return;
    }
    if (text == last_sent_preedit_) return;
    last_sent_preedit_ = text;
    int32_t len = static_cast<int32_t>(text.size());
    zwp_input_method_v2_set_preedit_string(im_, text.c_str(), len, len);
    zwp_input_method_v2_commit(im_, im_serial_);
    wl_display_flush(display_);
}

void WaylandBridge::clearPreedit() {
    if (!im_ || !im_active_) {
        last_sent_preedit_.clear();
        return;
    }
    if (last_sent_preedit_.empty()) return;
    last_sent_preedit_.clear();
    // Omit set_preedit_string before commit so wlroots/phoc leaves pending
    // preedit as NULL and GTK emits preedit-end (passing "" keeps preedit
    // active in GTK/VTE and hides the terminal cursor).
    zwp_input_method_v2_commit(im_, im_serial_);
    wl_display_flush(display_);
}

void WaylandBridge::commitText(const std::string& utf8_text) {
    if (utf8_text.empty()) return;

    if (im_ && im_active_) {
        last_sent_preedit_.clear();
        // Omit set_preedit_string before commit: any active preedit is cleared
        // cleanly (preedit-end), and normal commits never enter preedit mode.
        zwp_input_method_v2_commit_string(im_, utf8_text.c_str());
        zwp_input_method_v2_commit(im_, im_serial_);
        wl_display_flush(display_);
        return;
    }

    // Fallback when app does not activate text-input-v3 (e.g., legacy XWayland)
    if (isPureAscii(utf8_text)) {
        for (char c : utf8_text) {
            sendAsciiChar(c);
        }
    } else {
        // Put UTF-8 text on clipboard and send Ctrl+V
        GtkClipboard* clip = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
        if (clip) {
            gtk_clipboard_set_text(clip, utf8_text.c_str(), static_cast<gint>(utf8_text.size()));
            gtk_clipboard_store(clip);
        }
        sendKey(KEY_V, MOD_CTRL);
    }
}

void WaylandBridge::sendKey(uint32_t evdev_keycode, uint32_t mods) {
    if (!vk_) return;
    uint32_t t = nowMs();
    if (mods != MOD_NONE) {
        zwp_virtual_keyboard_v1_modifiers(vk_, mods, 0, 0, 0);
    }
    zwp_virtual_keyboard_v1_key(vk_, t, evdev_keycode, WL_KEYBOARD_KEY_STATE_PRESSED);
    zwp_virtual_keyboard_v1_key(vk_, t + 1, evdev_keycode, WL_KEYBOARD_KEY_STATE_RELEASED);
    if (mods != MOD_NONE) {
        zwp_virtual_keyboard_v1_modifiers(vk_, 0, 0, 0, 0);
    }
    wl_display_flush(display_);
}

void WaylandBridge::sendAsciiChar(char ch, uint32_t extra_mods) {
    // If no Ctrl/Alt modifier and IM is active, prefer commit_string for printable ASCII
    if (extra_mods == MOD_NONE && im_ && im_active_ && ch >= 0x20 && ch < 0x7F) {
        std::string s(1, ch);
        commitText(s);
        return;
    }

    AsciiMap m{};
    if (mapAsciiToEvdev(ch, m)) {
        uint32_t mods = extra_mods | (m.shift ? MOD_SHIFT : MOD_NONE);
        sendKey(m.keycode, mods);
    }
}

void WaylandBridge::triggerHaptic(HapticKind kind) {
    uint64_t now = nowMs64();
    if (now - last_haptic_ms_ < 15) {
        return;
    }
    last_haptic_ms_ = now;

    GDBusConnection* conn = dbus_conn_;
    if (!conn) {
        if (!haptic_conn_) {
            haptic_conn_ = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
        }
        conn = haptic_conn_;
    }
    if (!conn) return;

    const char* event_name = (kind == HapticKind::KeyPress) ? "key-pressed" : "button-released";

    GVariantBuilder hints;
    g_variant_builder_init(&hints, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&hints, "{sv}", "important", g_variant_new_boolean(TRUE));

    GVariant* params = g_variant_new("(ssa{sv}i)",
                                     "sm.puri.OSK0",
                                     event_name,
                                     &hints,
                                     -1);

    g_dbus_connection_call(
        conn,
        "org.sigxcpu.Feedback",
        "/org/sigxcpu/Feedback",
        "org.sigxcpu.Feedback",
        "TriggerFeedback",
        params,
        nullptr,
        G_DBUS_CALL_FLAGS_NONE,
        200,
        nullptr,
        nullptr,
        nullptr);
}

void WaylandBridge::setupDbus() {
    GError* err = nullptr;
    dbus_node_info_ = g_dbus_node_info_new_for_xml(kOskDbusXml, &err);
    if (err) {
        std::cerr << "[WaylandBridge] DBus XML error: " << err->message << "\n";
        g_error_free(err);
        return;
    }

    dbus_owner_id_ = g_bus_own_name(
        G_BUS_TYPE_SESSION,
        "sm.puri.OSK0",
        static_cast<GBusNameOwnerFlags>(G_BUS_NAME_OWNER_FLAGS_ALLOW_REPLACEMENT |
                                        G_BUS_NAME_OWNER_FLAGS_REPLACE),
        onBusAcquired,
        nullptr,
        onNameLost,
        this,
        nullptr);
}

void WaylandBridge::onBusAcquired(GDBusConnection* conn, const gchar*, gpointer user_data) {
    auto* self = static_cast<WaylandBridge*>(user_data);
    self->dbus_conn_ = conn;

    static const GDBusInterfaceVTable kVTable = {
        .method_call = handleMethodCall,
        .get_property = handleGetProperty,
        .set_property = nullptr,
        .padding = {nullptr}
    };

    GError* err = nullptr;
    self->dbus_reg_id_ = g_dbus_connection_register_object(
        conn,
        "/sm/puri/OSK0",
        self->dbus_node_info_->interfaces[0],
        &kVTable,
        self,
        nullptr,
        &err);
    if (err) {
        std::cerr << "[WaylandBridge] Failed to register /sm/puri/OSK0: " << err->message << "\n";
        g_error_free(err);
    }
}

void WaylandBridge::onNameLost(GDBusConnection*, const gchar*, gpointer) {
    std::cerr << "[WaylandBridge] Lost DBus name sm.puri.OSK0 (replaced by another OSK)\n";
    gtk_main_quit();
}

void WaylandBridge::handleMethodCall(GDBusConnection*, const gchar*, const gchar*,
                                     const gchar*, const gchar* method_name,
                                     GVariant* parameters, GDBusMethodInvocation* invocation,
                                     gpointer user_data) {
    auto* self = static_cast<WaylandBridge*>(user_data);
    if (std::strcmp(method_name, "SetVisible") == 0) {
        gboolean vis = FALSE;
        g_variant_get(parameters, "(b)", &vis);
        if (self->on_dbus_visible_) {
            self->on_dbus_visible_(vis != FALSE);
        }
        g_dbus_method_invocation_return_value(invocation, nullptr);
    } else {
        g_dbus_method_invocation_return_error(
            invocation, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD,
            "Unknown method: %s", method_name);
    }
}

GVariant* WaylandBridge::handleGetProperty(GDBusConnection*, const gchar*, const gchar*,
                                           const gchar*, const gchar* property_name,
                                           GError**, gpointer user_data) {
    auto* self = static_cast<WaylandBridge*>(user_data);
    if (std::strcmp(property_name, "Visible") == 0) {
        return g_variant_new_boolean(self->dbus_visible_ ? TRUE : FALSE);
    }
    return nullptr;
}

void WaylandBridge::notifyVisibleChanged(bool visible) {
    if (dbus_visible_ == visible) return;
    dbus_visible_ = visible;
    if (!dbus_conn_) return;

    GVariantBuilder changed;
    g_variant_builder_init(&changed, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&changed, "{sv}", "Visible",
                          g_variant_new_boolean(visible ? TRUE : FALSE));

    GVariantBuilder invalidated;
    g_variant_builder_init(&invalidated, G_VARIANT_TYPE("as"));

    g_dbus_connection_emit_signal(
        dbus_conn_,
        nullptr,
        "/sm/puri/OSK0",
        "org.freedesktop.DBus.Properties",
        "PropertiesChanged",
        g_variant_new("(sa{sv}as)", "sm.puri.OSK0", &changed, &invalidated),
        nullptr);
}

} // namespace sogou_ime
