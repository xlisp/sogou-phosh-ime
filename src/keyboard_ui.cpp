#include "keyboard_ui.hpp"

#include <gtk-layer-shell.h>
#include <linux/input-event-codes.h>

#include <algorithm>
#include <cctype>
#include <iostream>

namespace sogou_ime {

namespace {

constexpr int kPreeditBarHeight = 28;
constexpr int kCandBarHeight    = 44;
constexpr int kKeyAreaHeight    = 216;
constexpr int kTotalOskHeight   = kPreeditBarHeight + kCandBarHeight + kKeyAreaHeight;

const char* kKeyboardCss = R"CSS(
window.sogou-osk {
    background-color: #16181d;
    color: #f0f2f5;
    font-family: "Noto Sans CJK SC", "WenQuanYi Micro Hei", sans-serif;
}

.preedit-strip {
    background-color: #1e222a;
    border-bottom: 1px solid #2b313d;
    padding: 2px 6px;
}

.preedit-text {
    color: #5ea6ff;
    font-size: 13px;
    font-weight: 600;
    padding: 0 4px;
}

button.preedit-clear {
    background-image: none;
    background-color: #262c37;
    color: #cbd5e1;
    border: none;
    border-radius: 5px;
    padding: 0 8px;
    min-height: 22px;
    min-width: 36px;
    font-size: 12px;
    box-shadow: none;
}

button.preedit-clear:disabled {
    background-color: transparent;
    color: transparent;
}

.cand-strip {
    background-color: #1b1f27;
    border-bottom: 1px solid #2b313d;
    padding: 3px 4px;
    min-height: 36px;
}

button.cand-btn {
    background-image: none;
    background-color: transparent;
    color: #eef2f8;
    border: none;
    border-radius: 6px;
    padding: 2px 8px;
    min-height: 32px;
    min-width: 34px;
    font-size: 16px;
    font-weight: 500;
    box-shadow: none;
}

button.cand-btn:active {
    background-color: #2f5fb8;
    color: #ffffff;
}

button.cand-first {
    color: #6ab0ff;
    font-weight: 700;
}

button.cand-nav {
    background-image: none;
    background-color: #262c37;
    color: #cbd5e1;
    border: none;
    border-radius: 6px;
    padding: 2px 7px;
    min-height: 30px;
    min-width: 28px;
    font-size: 13px;
    box-shadow: none;
}

button.cand-nav:active {
    background-color: #3c4657;
}

.key-area {
    padding: 5px 3px 7px 3px;
    background-color: #16181d;
}

button.key-char {
    background-image: none;
    background-color: #2a2f3a;
    color: #f4f6fa;
    border: none;
    border-radius: 7px;
    min-height: 44px;
    min-width: 24px;
    padding: 0 2px;
    margin: 2px;
    font-size: 18px;
    font-weight: 500;
    box-shadow: 0 1px 0 rgba(0, 0, 0, 0.45);
}

button.key-char:active {
    background-color: #4678d6;
    color: #ffffff;
}

button.key-fn {
    background-image: none;
    background-color: #212630;
    color: #d6dde8;
    border: none;
    border-radius: 7px;
    min-height: 44px;
    min-width: 32px;
    padding: 0 4px;
    margin: 2px;
    font-size: 14px;
    font-weight: 600;
    box-shadow: 0 1px 0 rgba(0, 0, 0, 0.45);
}

button.key-fn:active {
    background-color: #3a4354;
}

button.key-fn-active {
    background-image: none;
    background-color: #2e65d1;
    color: #ffffff;
    border: none;
    border-radius: 7px;
    min-height: 44px;
    min-width: 32px;
    padding: 0 4px;
    margin: 2px;
    font-size: 14px;
    font-weight: 700;
    box-shadow: 0 1px 0 rgba(0, 0, 0, 0.45);
}

button.key-space {
    background-image: none;
    background-color: #2a2f3a;
    color: #d4dce8;
    border: none;
    border-radius: 7px;
    min-height: 44px;
    padding: 0 6px;
    margin: 2px;
    font-size: 14px;
    font-weight: 500;
    box-shadow: 0 1px 0 rgba(0, 0, 0, 0.45);
}

button.key-space:active {
    background-color: #4678d6;
    color: #ffffff;
}

button.key-enter {
    background-image: none;
    background-color: #2b64d2;
    color: #ffffff;
    border: none;
    border-radius: 7px;
    min-height: 44px;
    min-width: 48px;
    padding: 0 6px;
    margin: 2px;
    font-size: 15px;
    font-weight: 700;
    box-shadow: 0 1px 0 rgba(0, 0, 0, 0.45);
}

button.key-enter:active {
    background-color: #1f4da8;
}

button.cand-grid-btn {
    background-image: none;
    background-color: #242934;
    color: #f1f5f9;
    border: none;
    border-radius: 7px;
    min-height: 42px;
    padding: 2px 4px;
    margin: 2px;
    font-size: 16px;
    box-shadow: none;
}

button.cand-grid-btn:active {
    background-color: #2e65d1;
    color: #ffffff;
}

button.key-arrow {
    background-image: none;
    background-color: #1e2634;
    color: #6bc7f8;
    border: 1px solid #2d3c52;
    border-radius: 5px;
    min-height: 32px;
    min-width: 28px;
    padding: 0 3px;
    margin: 1px 2px;
    font-size: 15px;
    font-weight: 700;
    box-shadow: none;
}

button.key-arrow:active {
    background-color: #0090ca;
    border-color: #38bdf8;
    color: #ffffff;
}

.key-area button.key-arrow {
    min-height: 44px;
    margin: 2px;
    border-radius: 7px;
    font-size: 17px;
}

/* ===== TWRP-inspired English Keyboard Theme ===== */
window.sogou-osk.twrp-mode {
    background-color: #0f1217;
}

window.sogou-osk.twrp-mode .preedit-strip {
    background-color: #141820;
    border-bottom: 1px solid #222936;
}

window.sogou-osk.twrp-mode .preedit-text {
    color: #38bdf8;
}

window.sogou-osk.twrp-mode .cand-strip {
    background-color: #13171e;
    border-bottom: 1px solid #222a36;
    padding: 3px 2px;
}

window.sogou-osk.twrp-mode .key-area {
    background-color: #0f1217;
    padding: 4px 2px 6px 2px;
}

button.twrp-key {
    background-image: none;
    background-color: #20252e;
    color: #f3f6fa;
    border: 1px solid #2e3645;
    border-radius: 4px;
    min-height: 44px;
    min-width: 24px;
    padding: 0;
    margin: 2px;
    font-size: 18px;
    font-weight: 500;
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.04);
}

button.twrp-key:active {
    background-color: #0090ca;
    border-color: #38bdf8;
    color: #ffffff;
}

label.twrp-main {
    font-size: 18px;
    font-weight: 500;
    color: #f3f6fa;
    margin-top: 4px;
}

label.twrp-hint {
    font-size: 10px;
    font-weight: 600;
    color: #7d90aa;
    margin-top: 1px;
    margin-right: 3px;
}

button.twrp-key:active label.twrp-main {
    color: #ffffff;
}

button.twrp-key:active label.twrp-hint {
    color: #d8f3ff;
}

button.twrp-fn {
    background-image: none;
    background-color: #171b22;
    color: #cbd5e1;
    border: 1px solid #272f3d;
    border-radius: 4px;
    min-height: 44px;
    min-width: 30px;
    padding: 0 4px;
    margin: 2px;
    font-size: 13px;
    font-weight: 600;
    box-shadow: none;
}

button.twrp-fn:active {
    background-color: #0090ca;
    border-color: #38bdf8;
    color: #ffffff;
}

button.twrp-fn-active {
    background-image: none;
    background-color: #0090ca;
    color: #ffffff;
    border: 1px solid #38bdf8;
    border-radius: 4px;
    min-height: 44px;
    min-width: 30px;
    padding: 0 4px;
    margin: 2px;
    font-size: 13px;
    font-weight: 700;
    box-shadow: none;
}

button.twrp-space {
    background-image: none;
    background-color: #20252e;
    color: #93a3b8;
    border: 1px solid #2e3645;
    border-radius: 4px;
    min-height: 44px;
    padding: 0 6px;
    margin: 2px;
    font-size: 13px;
    font-weight: 600;
    letter-spacing: 1px;
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.04);
}

button.twrp-space:active {
    background-color: #0090ca;
    border-color: #38bdf8;
    color: #ffffff;
}

button.twrp-enter {
    background-image: none;
    background-color: #0090ca;
    color: #ffffff;
    border: 1px solid #1ca8e3;
    border-radius: 4px;
    min-height: 44px;
    min-width: 48px;
    padding: 0 6px;
    margin: 2px;
    font-size: 16px;
    font-weight: 700;
    box-shadow: none;
}

button.twrp-enter:active {
    background-color: #006c99;
    border-color: #0090ca;
}

button.twrp-bar-btn {
    background-image: none;
    background-color: #1b2029;
    color: #d4dde8;
    border: 1px solid #2a3342;
    border-radius: 4px;
    min-height: 32px;
    min-width: 24px;
    padding: 0 2px;
    margin: 1px 1px;
    font-size: 11px;
    font-weight: 600;
    box-shadow: none;
}

button.twrp-bar-btn:active {
    background-color: #0090ca;
    border-color: #38bdf8;
    color: #ffffff;
}

button.twrp-bar-active {
    background-image: none;
    background-color: #0090ca;
    color: #ffffff;
    border: 1px solid #38bdf8;
    border-radius: 4px;
    min-height: 32px;
    min-width: 24px;
    padding: 0 2px;
    margin: 1px 1px;
    font-size: 11px;
    font-weight: 700;
    box-shadow: none;
}

window.sogou-osk.twrp-mode button.key-arrow {
    min-width: 24px;
    padding: 0 2px;
    margin: 1px 1px;
}

button.haptic-on {
    background-image: none;
    background-color: #1e3347;
    color: #7dd3fc;
    border: 1px solid #284c6b;
    border-radius: 5px;
    padding: 0 6px;
    min-height: 22px;
    min-width: 42px;
    font-size: 11px;
    font-weight: 600;
    box-shadow: none;
}

button.haptic-off {
    background-image: none;
    background-color: #262c37;
    color: #7b8698;
    border: none;
    border-radius: 5px;
    padding: 0 6px;
    min-height: 22px;
    min-width: 42px;
    font-size: 11px;
    box-shadow: none;
}
)CSS";

void clearContainer(GtkWidget* container) {
    GList* children = gtk_container_get_children(GTK_CONTAINER(container));
    for (GList* iter = children; iter != nullptr; iter = iter->next) {
        gtk_widget_destroy(GTK_WIDGET(iter->data));
    }
    g_list_free(children);
}

} // namespace

KeyboardUI::KeyboardUI(PinyinEngine& engine, WaylandBridge& bridge)
    : engine_(engine), bridge_(bridge) {}

KeyboardUI::~KeyboardUI() {
    stopKeyRepeat();
}

bool KeyboardUI::init() {
    applyCss();
    buildUi();
    return window_ != nullptr;
}

void KeyboardUI::applyCss() {
    GtkCssProvider* provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider, kKeyboardCss, -1, nullptr);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}

void KeyboardUI::buildUi() {
    window_ = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_widget_set_name(window_, "sogou-phosh-osk");
    gtk_style_context_add_class(gtk_widget_get_style_context(window_), "sogou-osk");
    gtk_window_set_decorated(GTK_WINDOW(window_), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(window_), FALSE);
    gtk_window_set_accept_focus(GTK_WINDOW(window_), FALSE);
    gtk_window_set_focus_on_map(GTK_WINDOW(window_), FALSE);
    gtk_widget_set_size_request(window_, -1, kTotalOskHeight);

    // Configure Wayland wlr-layer-shell for Phosh with FIXED exclusive zone
    // (prevents Phosh/Terminator from resizing & flashing while typing)
    gtk_layer_init_for_window(GTK_WINDOW(window_));
    gtk_layer_set_layer(GTK_WINDOW(window_), GTK_LAYER_SHELL_LAYER_OVERLAY);
    gtk_layer_set_namespace(GTK_WINDOW(window_), "osk");
    gtk_layer_set_anchor(GTK_WINDOW(window_), GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
    gtk_layer_set_anchor(GTK_WINDOW(window_), GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
    gtk_layer_set_anchor(GTK_WINDOW(window_), GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
    gtk_layer_set_anchor(GTK_WINDOW(window_), GTK_LAYER_SHELL_EDGE_TOP, FALSE);
    gtk_layer_set_keyboard_mode(GTK_WINDOW(window_), GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
    gtk_layer_set_exclusive_zone(GTK_WINDOW(window_), kTotalOskHeight);

    root_box_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(root_box_, -1, kTotalOskHeight);
    gtk_container_add(GTK_CONTAINER(window_), root_box_);

    // Row 0a: Fixed-height Preedit / Status strip (always visible so height never shifts)
    preedit_row_ = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_size_request(preedit_row_, -1, kPreeditBarHeight);
    gtk_style_context_add_class(gtk_widget_get_style_context(preedit_row_), "preedit-strip");
    preedit_label_ = gtk_label_new("搜狗拼音");
    gtk_label_set_xalign(GTK_LABEL(preedit_label_), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(preedit_label_), PANGO_ELLIPSIZE_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(preedit_label_), "preedit-text");
    gtk_box_pack_start(GTK_BOX(preedit_row_), preedit_label_, TRUE, TRUE, 2);

    clear_preedit_btn_ = gtk_button_new_with_label("清空");
    gtk_widget_set_can_focus(clear_preedit_btn_, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(clear_preedit_btn_), "preedit-clear");
    attachHaptic(clear_preedit_btn_);
    g_signal_connect_swapped(clear_preedit_btn_, "clicked",
                             G_CALLBACK(+[](KeyboardUI* self) { self->onClearPreedit(); }), this);

    haptic_btn_ = gtk_button_new_with_label("振:开");
    gtk_widget_set_can_focus(haptic_btn_, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(haptic_btn_), "haptic-on");
    g_signal_connect_swapped(haptic_btn_, "clicked",
                             G_CALLBACK(+[](KeyboardUI* self) { self->toggleHaptic(); }), this);

    GtkWidget* switch_sys_btn = gtk_button_new_with_label("⇄系统键盘");
    gtk_widget_set_can_focus(switch_sys_btn, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(switch_sys_btn), "preedit-clear");
    attachHaptic(switch_sys_btn);
    g_signal_connect(switch_sys_btn, "clicked",
                     G_CALLBACK(+[](GtkButton*, gpointer data) {
                         auto* self = static_cast<KeyboardUI*>(data);
                         self->hideKeyboard();
                         g_spawn_command_line_async("/usr/local/bin/sogou-phosh-switch stevia", nullptr);
                     }),
                     this);

    gtk_box_pack_end(GTK_BOX(preedit_row_), switch_sys_btn, FALSE, FALSE, 2);
    gtk_box_pack_end(GTK_BOX(preedit_row_), haptic_btn_, FALSE, FALSE, 2);
    gtk_box_pack_end(GTK_BOX(preedit_row_), clear_preedit_btn_, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(root_box_), preedit_row_, FALSE, FALSE, 0);

    // Row 0b: Fixed-height Candidate / Quick toolbar strip
    cand_bar_ = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_widget_set_size_request(cand_bar_, -1, kCandBarHeight);
    gtk_style_context_add_class(gtk_widget_get_style_context(cand_bar_), "cand-strip");
    gtk_box_pack_start(GTK_BOX(root_box_), cand_bar_, FALSE, FALSE, 0);

    // Main keyboard area (fixed height)
    key_area_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_size_request(key_area_, -1, kKeyAreaHeight);
    gtk_style_context_add_class(gtk_widget_get_style_context(key_area_), "key-area");
    gtk_box_pack_start(GTK_BOX(root_box_), key_area_, TRUE, TRUE, 0);

    rebuildTopBar();
    rebuildKeyArea();
}

void KeyboardUI::showKeyboard() {
    user_forced_hide_ = false;
    if (!visible_) {
        visible_ = true;
        gtk_layer_set_exclusive_zone(GTK_WINDOW(window_), kTotalOskHeight);
        gtk_widget_show_all(window_);
        bridge_.notifyVisibleChanged(true);
    }
}

void KeyboardUI::hideKeyboard() {
    stopKeyRepeat();
    if (engine_.hasPreedit()) {
        engine_.clear();
        bridge_.clearPreedit();
        bool was_expanded = expanded_cands_;
        expanded_cands_ = false;
        cand_page_ = 0;
        rebuildTopBar();
        if (was_expanded) rebuildKeyArea();
    }
    if (visible_) {
        visible_ = false;
        gtk_layer_set_exclusive_zone(GTK_WINDOW(window_), 0);
        gtk_widget_hide(window_);
        bridge_.notifyVisibleChanged(false);
    }
}

void KeyboardUI::onImActiveChanged(bool active) {
    if (active) {
        if (!user_forced_hide_) {
            showKeyboard();
        }
    } else {
        user_forced_hide_ = false;
        hideKeyboard();
    }
}

void KeyboardUI::onDbusSetVisible(bool visible) {
    if (visible) {
        showKeyboard();
    } else {
        user_forced_hide_ = true;
        hideKeyboard();
    }
}

bool KeyboardUI::isTwrpMode() const {
    return layer_ == KeyboardLayer::EN || layer_ == KeyboardLayer::SYM_EN;
}

void KeyboardUI::updateThemeClass() {
    if (!window_) return;
    GtkStyleContext* ctx = gtk_widget_get_style_context(window_);
    if (isTwrpMode()) {
        gtk_style_context_add_class(ctx, "twrp-mode");
    } else {
        gtk_style_context_remove_class(ctx, "twrp-mode");
    }
}

void KeyboardUI::vibrateKey(HapticKind kind) {
    if (haptic_enabled_) {
        bridge_.triggerHaptic(kind);
    }
}

void KeyboardUI::attachHaptic(GtkWidget* btn) {
    g_signal_connect(btn, "state-flags-changed",
                     G_CALLBACK(+[](GtkWidget* widget, GtkStateFlags old_flags, gpointer data) {
                         GtkStateFlags cur = gtk_widget_get_state_flags(widget);
                         if (!(old_flags & GTK_STATE_FLAG_ACTIVE) && (cur & GTK_STATE_FLAG_ACTIVE)) {
                             g_object_set_data(G_OBJECT(widget), "lp-fired", GINT_TO_POINTER(0));
                             static_cast<KeyboardUI*>(data)->vibrateKey(HapticKind::KeyPress);
                         }
                     }),
                     this);
}

void KeyboardUI::toggleHaptic() {
    haptic_enabled_ = !haptic_enabled_;
    if (haptic_btn_) {
        GtkStyleContext* ctx = gtk_widget_get_style_context(haptic_btn_);
        if (haptic_enabled_) {
            gtk_button_set_label(GTK_BUTTON(haptic_btn_), "振:开");
            gtk_style_context_remove_class(ctx, "haptic-off");
            gtk_style_context_add_class(ctx, "haptic-on");
            vibrateKey(HapticKind::KeyPress);
        } else {
            gtk_button_set_label(GTK_BUTTON(haptic_btn_), "振:关");
            gtk_style_context_remove_class(ctx, "haptic-on");
            gtk_style_context_add_class(ctx, "haptic-off");
        }
    }
}

GtkWidget* KeyboardUI::makeKeyButton(const std::string& label,
                                     const std::string& css_class,
                                     GCallback callback,
                                     gpointer user_data,
                                     bool expand) {
    GtkWidget* btn = gtk_button_new_with_label(label.c_str());
    gtk_widget_set_can_focus(btn, FALSE);
    gtk_widget_set_hexpand(btn, expand ? TRUE : FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), css_class.c_str());
    attachHaptic(btn);
    if (callback) {
        g_signal_connect(btn, "clicked", callback, user_data);
    }
    return btn;
}

GtkWidget* KeyboardUI::makeTwrpDualKey(char primary_ch, char secondary_ch, bool expand) {
    GtkWidget* btn = gtk_button_new();
    gtk_widget_set_can_focus(btn, FALSE);
    gtk_widget_set_hexpand(btn, expand ? TRUE : FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "twrp-key");

    GtkWidget* overlay = gtk_overlay_new();
    std::string primary_str(1, primary_ch);
    GtkWidget* main_lbl = gtk_label_new(primary_str.c_str());
    gtk_widget_set_halign(main_lbl, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(main_lbl, GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(main_lbl), "twrp-main");
    gtk_container_add(GTK_CONTAINER(overlay), main_lbl);

    if (secondary_ch != '\0') {
        std::string hint_str(1, secondary_ch);
        GtkWidget* hint_lbl = gtk_label_new(hint_str.c_str());
        gtk_widget_set_halign(hint_lbl, GTK_ALIGN_END);
        gtk_widget_set_valign(hint_lbl, GTK_ALIGN_START);
        gtk_style_context_add_class(gtk_widget_get_style_context(hint_lbl), "twrp-hint");
        gtk_overlay_add_overlay(GTK_OVERLAY(overlay), hint_lbl);
        gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(overlay), hint_lbl, TRUE);
    }

    gtk_container_add(GTK_CONTAINER(btn), overlay);
    attachHaptic(btn);

    g_object_set_data(G_OBJECT(btn), "ch-primary", GINT_TO_POINTER(static_cast<int>(primary_ch)));
    g_object_set_data(G_OBJECT(btn), "ch-secondary", GINT_TO_POINTER(static_cast<int>(secondary_ch)));

    g_signal_connect(btn, "clicked",
                     G_CALLBACK(+[](GtkButton* b, gpointer data) {
                         auto* self = static_cast<KeyboardUI*>(data);
                         if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "lp-fired"))) {
                             g_object_set_data(G_OBJECT(b), "lp-fired", GINT_TO_POINTER(0));
                             return;
                         }
                         char c = static_cast<char>(
                             GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "ch-primary")));
                         self->onEnglishLetter(c);
                     }),
                     this);

    if (secondary_ch != '\0') {
        GtkGesture* lp = gtk_gesture_long_press_new(btn);
        g_object_set(lp, "delay-factor", 0.65, nullptr);
        g_object_set_data_full(G_OBJECT(btn), "dual-lp-gesture", lp, g_object_unref);
        g_object_set_data(G_OBJECT(lp), "owner-btn", btn);
        g_signal_connect(lp, "pressed",
                         G_CALLBACK(+[](GtkGestureLongPress* g, gdouble, gdouble, gpointer data) {
                             auto* self = static_cast<KeyboardUI*>(data);
                             GtkWidget* owner = GTK_WIDGET(g_object_get_data(G_OBJECT(g), "owner-btn"));
                             if (!owner) return;
                             g_object_set_data(G_OBJECT(owner), "lp-fired", GINT_TO_POINTER(1));
                             self->vibrateKey(HapticKind::KeyTick);
                             char sec = static_cast<char>(
                                 GPOINTER_TO_INT(g_object_get_data(G_OBJECT(owner), "ch-secondary")));
                             if (sec != '\0') {
                                 self->onEnglishLetter(sec);
                             }
                         }),
                         this);
    }

    return btn;
}

GtkWidget* KeyboardUI::makeRepeatKeyButton(const std::string& label,
                                           const std::string& css_class,
                                           std::function<void()> on_step,
                                           bool expand) {
    GtkWidget* btn = makeKeyButton(label, css_class, nullptr, this, expand);

    auto* fn_ptr = new std::function<void()>(std::move(on_step));
    g_object_set_data_full(
        G_OBJECT(btn), "repeat-fn", fn_ptr,
        +[](gpointer p) { delete static_cast<std::function<void()>*>(p); });

    // Single tap: guaranteed exactly 1 step via "clicked"
    g_signal_connect(btn, "clicked",
                     G_CALLBACK(+[](GtkButton* b, gpointer) {
                         if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "lp-fired"))) {
                             g_object_set_data(G_OBJECT(b), "lp-fired", GINT_TO_POINTER(0));
                             return;
                         }
                         auto* fn = static_cast<std::function<void()>*>(
                             g_object_get_data(G_OBJECT(b), "repeat-fn"));
                         if (fn && *fn) (*fn)();
                     }),
                     this);

    // Safe touch/mouse long-press repeat via GtkGestureLongPress
    GtkGesture* lp = gtk_gesture_long_press_new(btn);
    g_object_set(lp, "delay-factor", 0.72, nullptr);
    g_object_set_data_full(G_OBJECT(btn), "repeat-lp-gesture", lp, g_object_unref);
    g_object_set_data(G_OBJECT(lp), "owner-btn", btn);
    g_signal_connect(lp, "pressed",
                     G_CALLBACK(+[](GtkGestureLongPress* g, gdouble, gdouble, gpointer data) {
                         auto* self = static_cast<KeyboardUI*>(data);
                         GtkWidget* owner = GTK_WIDGET(g_object_get_data(G_OBJECT(g), "owner-btn"));
                         if (!owner) return;
                         auto* fn = static_cast<std::function<void()>*>(
                             g_object_get_data(G_OBJECT(owner), "repeat-fn"));
                         if (!fn || !*fn) return;
                         self->stopKeyRepeat();
                         g_object_set_data(G_OBJECT(owner), "lp-fired", GINT_TO_POINTER(1));
                         self->repeat_gesture_ = GTK_GESTURE(g);
                         self->repeat_btn_ = owner;
                         self->repeat_action_ = *fn;
                         self->vibrateKey(HapticKind::KeyTick);
                         (*fn)();
                         if (self->repeat_btn_ == owner) {
                             self->repeat_timer_ = g_timeout_add(80, onKeyRepeatTimer, self);
                         }
                     }),
                     this);
    g_signal_connect(lp, "end",
                     G_CALLBACK(+[](GtkGesture* g, GdkEventSequence*, gpointer data) {
                         auto* self = static_cast<KeyboardUI*>(data);
                         if (self->repeat_gesture_ == g) {
                             self->stopKeyRepeat();
                         }
                     }),
                     this);
    g_signal_connect(lp, "cancelled",
                     G_CALLBACK(+[](GtkGestureLongPress* g, gpointer data) {
                         auto* self = static_cast<KeyboardUI*>(data);
                         if (self->repeat_gesture_ == GTK_GESTURE(g)) {
                             self->stopKeyRepeat();
                         }
                     }),
                     this);
    g_signal_connect(btn, "destroy",
                     G_CALLBACK(+[](GtkWidget* w, gpointer data) {
                         auto* self = static_cast<KeyboardUI*>(data);
                         if (self->repeat_btn_ == w) {
                             self->stopKeyRepeat();
                         }
                     }),
                     this);
    return btn;
}

GtkWidget* KeyboardUI::makeBackspaceButton(const std::string& css_class) {
    return makeRepeatKeyButton("⌫", css_class, [this]() { onBackspaceStep(); }, true);
}

GtkWidget* KeyboardUI::makeArrowButton(const std::string& label,
                                       uint32_t evdev_keycode,
                                       bool expand) {
    return makeRepeatKeyButton(
        label, "key-arrow",
        [this, evdev_keycode]() { onArrowKey(evdev_keycode); },
        expand);
}

void KeyboardUI::rebuildTopBar() {
    updateThemeClass();
    clearContainer(cand_bar_);

    if (engine_.hasPreedit()) {
        std::string pre = engine_.displayPreedit();
        gtk_label_set_text(GTK_LABEL(preedit_label_), pre.c_str());
        gtk_widget_set_sensitive(clear_preedit_btn_, TRUE);
        gtk_button_set_label(GTK_BUTTON(clear_preedit_btn_), "清空");
        bridge_.setPreedit(pre);

        const auto& cands = engine_.candidates();
        constexpr size_t kPerPage = 12;
        size_t total_pages = cands.empty() ? 1 : (cands.size() + kPerPage - 1) / kPerPage;
        if (cand_page_ >= total_pages) cand_page_ = 0;

        size_t start = cand_page_ * kPerPage;
        size_t end = std::min(cands.size(), start + kPerPage);

        GtkWidget* scrolled = gtk_scrolled_window_new(nullptr, nullptr);
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
                                       GTK_POLICY_EXTERNAL, GTK_POLICY_NEVER);
        gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scrolled), FALSE);
        gtk_scrolled_window_set_min_content_width(GTK_SCROLLED_WINDOW(scrolled), 120);
        gtk_widget_set_hexpand(scrolled, TRUE);

        GtkWidget* cbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
        for (size_t i = start; i < end; ++i) {
            GtkWidget* b = gtk_button_new_with_label(cands[i].text.c_str());
            gtk_widget_set_can_focus(b, FALSE);
            gtk_style_context_add_class(gtk_widget_get_style_context(b), "cand-btn");
            if (i == 0) {
                gtk_style_context_add_class(gtk_widget_get_style_context(b), "cand-first");
            }
            attachHaptic(b);
            g_object_set_data(G_OBJECT(b), "cand-idx", GSIZE_TO_POINTER(i));
            g_signal_connect(b, "clicked",
                             G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                                 auto* self = static_cast<KeyboardUI*>(data);
                                 size_t idx = GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(btn), "cand-idx"));
                                 self->onCandidateSelected(idx);
                             }),
                             this);
            gtk_box_pack_start(GTK_BOX(cbox), b, FALSE, FALSE, 1);
        }
        gtk_container_add(GTK_CONTAINER(scrolled), cbox);
        gtk_box_pack_start(GTK_BOX(cand_bar_), scrolled, TRUE, TRUE, 0);

        // Prev page
        if (cand_page_ > 0) {
            GtkWidget* prev = makeKeyButton("◀", "cand-nav",
                                            G_CALLBACK(+[](GtkButton*, gpointer data) {
                                                auto* self = static_cast<KeyboardUI*>(data);
                                                if (self->cand_page_ > 0) --self->cand_page_;
                                                self->rebuildTopBar();
                                                if (self->expanded_cands_) self->rebuildKeyArea();
                                            }),
                                            this, false);
            gtk_box_pack_start(GTK_BOX(cand_bar_), prev, FALSE, FALSE, 1);
        }
        // Next page
        if (end < cands.size()) {
            GtkWidget* next = makeKeyButton("▶", "cand-nav",
                                            G_CALLBACK(+[](GtkButton*, gpointer data) {
                                                auto* self = static_cast<KeyboardUI*>(data);
                                                ++self->cand_page_;
                                                self->rebuildTopBar();
                                                if (self->expanded_cands_) self->rebuildKeyArea();
                                            }),
                                            this, false);
            gtk_box_pack_start(GTK_BOX(cand_bar_), next, FALSE, FALSE, 1);
        }
        // Expand grid toggle
        GtkWidget* exp = makeKeyButton(expanded_cands_ ? "⌃" : "⌄", "cand-nav",
                                       G_CALLBACK(+[](GtkButton*, gpointer data) {
                                           auto* self = static_cast<KeyboardUI*>(data);
                                           self->expanded_cands_ = !self->expanded_cands_;
                                           self->cand_page_ = 0;
                                           self->rebuildTopBar();
                                           self->rebuildKeyArea();
                                       }),
                                       this, false);
        gtk_box_pack_end(GTK_BOX(cand_bar_), exp, FALSE, FALSE, 1);
    } else {
        std::string mode_text = "搜狗拼音";
        if (layer_ == KeyboardLayer::EN) {
            mode_text = "English · TWRP";
            if (ctrl_sticky_) mode_text += " [CTRL]";
            if (alt_sticky_) mode_text += " [ALT]";
            if (caps_lock_) mode_text += " [CAPS]";
            else if (shift_once_) mode_text += " [SHIFT]";
        } else if (layer_ == KeyboardLayer::SYM_CN) {
            mode_text = "中文符号";
        } else if (layer_ == KeyboardLayer::SYM_EN) {
            mode_text = "符号 · TWRP";
            if (ctrl_sticky_) mode_text += " [CTRL]";
            if (alt_sticky_) mode_text += " [ALT]";
        } else if (layer_ == KeyboardLayer::TERM) {
            mode_text = "终端快捷键";
            if (ctrl_sticky_) mode_text += " [CTRL]";
            if (alt_sticky_) mode_text += " [ALT]";
        }
        gtk_label_set_text(GTK_LABEL(preedit_label_), mode_text.c_str());
        gtk_widget_set_sensitive(clear_preedit_btn_, FALSE);
        gtk_button_set_label(GTK_BUTTON(clear_preedit_btn_), " ");
        bridge_.clearPreedit();

        const auto& preds = engine_.predictions();
        if (cn_mode_ && !preds.empty()) {
            GtkWidget* scrolled = gtk_scrolled_window_new(nullptr, nullptr);
            gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
                                           GTK_POLICY_EXTERNAL, GTK_POLICY_NEVER);
            gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scrolled), FALSE);
            gtk_scrolled_window_set_min_content_width(GTK_SCROLLED_WINDOW(scrolled), 120);
            gtk_widget_set_hexpand(scrolled, TRUE);

            GtkWidget* pbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
            size_t shown = std::min<size_t>(preds.size(), 12);
            for (size_t i = 0; i < shown; ++i) {
                GtkWidget* b = gtk_button_new_with_label(preds[i].c_str());
                gtk_widget_set_can_focus(b, FALSE);
                gtk_style_context_add_class(gtk_widget_get_style_context(b), "cand-btn");
                attachHaptic(b);
                g_object_set_data_full(G_OBJECT(b), "pred-word", g_strdup(preds[i].c_str()), g_free);
                g_signal_connect(b, "clicked",
                                 G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                                     auto* self = static_cast<KeyboardUI*>(data);
                                     const char* w = static_cast<const char*>(
                                         g_object_get_data(G_OBJECT(btn), "pred-word"));
                                     if (w) self->onPredictionSelected(w);
                                 }),
                                 this);
                gtk_box_pack_start(GTK_BOX(pbox), b, FALSE, FALSE, 1);
            }
            gtk_container_add(GTK_CONTAINER(scrolled), pbox);
            gtk_box_pack_start(GTK_BOX(cand_bar_), scrolled, TRUE, TRUE, 0);
            GtkWidget* cls = makeKeyButton("×", "cand-nav",
                                           G_CALLBACK(+[](GtkButton*, gpointer data) {
                                               auto* self = static_cast<KeyboardUI*>(data);
                                               self->engine_.clearPredictions();
                                               self->rebuildTopBar();
                                           }),
                                           this, false);
            gtk_box_pack_end(GTK_BOX(cand_bar_), cls, FALSE, FALSE, 1);
        } else if (isTwrpMode()) {
            // TWRP English / Symbol top bar (Vim & Emacs ready):
            // Esc | Tab | Ctrl | Alt | ← | → | ↑ | ↓ | 终端 | ⌄
            GtkWidget* bar_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
            gtk_box_set_homogeneous(GTK_BOX(bar_box), TRUE);

            GtkWidget* esc_btn = makeKeyButton(
                "Esc", "twrp-bar-btn",
                G_CALLBACK(+[](GtkButton*, gpointer data) {
                    static_cast<KeyboardUI*>(data)->onRawControlKey(KEY_ESC);
                }),
                this, true);
            GtkWidget* tab_btn = makeKeyButton(
                "Tab", "twrp-bar-btn",
                G_CALLBACK(+[](GtkButton*, gpointer data) {
                    static_cast<KeyboardUI*>(data)->onRawControlKey(KEY_TAB);
                }),
                this, true);
            GtkWidget* ctrl_btn = makeKeyButton(
                "Ctrl", ctrl_sticky_ ? "twrp-bar-active" : "twrp-bar-btn",
                G_CALLBACK(+[](GtkButton*, gpointer data) {
                    auto* self = static_cast<KeyboardUI*>(data);
                    self->ctrl_sticky_ = !self->ctrl_sticky_;
                    self->rebuildTopBar();
                }),
                this, true);
            GtkWidget* alt_btn = makeKeyButton(
                "Alt", alt_sticky_ ? "twrp-bar-active" : "twrp-bar-btn",
                G_CALLBACK(+[](GtkButton*, gpointer data) {
                    auto* self = static_cast<KeyboardUI*>(data);
                    self->alt_sticky_ = !self->alt_sticky_;
                    self->rebuildTopBar();
                }),
                this, true);

            GtkWidget* left_btn  = makeArrowButton("←", KEY_LEFT, true);
            GtkWidget* right_btn = makeArrowButton("→", KEY_RIGHT, true);
            GtkWidget* up_btn    = makeArrowButton("↑", KEY_UP, true);
            GtkWidget* down_btn  = makeArrowButton("↓", KEY_DOWN, true);

            GtkWidget* term_btn = makeKeyButton(
                "终端", "twrp-bar-btn",
                G_CALLBACK(+[](GtkButton*, gpointer data) {
                    static_cast<KeyboardUI*>(data)->switchLayer(KeyboardLayer::TERM);
                }),
                this, true);
            GtkWidget* hide_btn = makeKeyButton(
                "⌄", "twrp-bar-btn",
                G_CALLBACK(+[](GtkButton*, gpointer data) {
                    static_cast<KeyboardUI*>(data)->onDbusSetVisible(false);
                }),
                this, true);

            gtk_box_pack_start(GTK_BOX(bar_box), esc_btn, TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(bar_box), tab_btn, TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(bar_box), ctrl_btn, TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(bar_box), alt_btn, TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(bar_box), left_btn, TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(bar_box), right_btn, TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(bar_box), up_btn, TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(bar_box), down_btn, TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(bar_box), term_btn, TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(bar_box), hide_btn, TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(cand_bar_), bar_box, TRUE, TRUE, 0);
        } else if (layer_ == KeyboardLayer::TERM) {
            // Terminal mode top bar: quick Vim/shell symbols + 键盘 + ⌄
            const char* quick_term[] = {":", ";", "/", "-", ",", "."};
            for (int i = 0; i < 6; ++i) {
                GtkWidget* b = gtk_button_new_with_label(quick_term[i]);
                gtk_widget_set_can_focus(b, FALSE);
                gtk_style_context_add_class(gtk_widget_get_style_context(b), "cand-btn");
                attachHaptic(b);
                g_object_set_data(G_OBJECT(b), "ch", GINT_TO_POINTER(static_cast<int>(quick_term[i][0])));
                g_signal_connect(b, "clicked",
                                 G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                                     auto* self = static_cast<KeyboardUI*>(data);
                                     char c = static_cast<char>(
                                         GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "ch")));
                                     self->onEnglishLetter(c);
                                 }),
                                 this);
                gtk_box_pack_start(GTK_BOX(cand_bar_), b, TRUE, TRUE, 0);
            }

            GtkWidget* back_btn = makeKeyButton(
                "键盘", "cand-nav",
                G_CALLBACK(+[](GtkButton*, gpointer data) {
                    auto* self = static_cast<KeyboardUI*>(data);
                    self->switchLayer(self->cn_mode_ ? KeyboardLayer::CN : KeyboardLayer::EN);
                }),
                this, false);
            gtk_box_pack_end(GTK_BOX(cand_bar_), back_btn, FALSE, FALSE, 1);

            GtkWidget* hide_btn = makeKeyButton("⌄", "cand-nav",
                                                G_CALLBACK(+[](GtkButton*, gpointer data) {
                                                    auto* self = static_cast<KeyboardUI*>(data);
                                                    self->onDbusSetVisible(false);
                                                }),
                                                this, false);
            gtk_box_pack_end(GTK_BOX(cand_bar_), hide_btn, FALSE, FALSE, 1);
        } else {
            // Chinese idle utility bar: ？ ！ 、 ： + ← → ↑ ↓ + 终端 + ⌄
            const char* quick_puncts[] = {"？", "！", "、", "："};
            for (int i = 0; i < 4; ++i) {
                GtkWidget* b = gtk_button_new_with_label(quick_puncts[i]);
                gtk_widget_set_can_focus(b, FALSE);
                gtk_style_context_add_class(gtk_widget_get_style_context(b), "cand-btn");
                attachHaptic(b);
                g_object_set_data_full(G_OBJECT(b), "punct", g_strdup(quick_puncts[i]), g_free);
                g_signal_connect(b, "clicked",
                                 G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                                     auto* self = static_cast<KeyboardUI*>(data);
                                     const char* p = static_cast<const char*>(
                                         g_object_get_data(G_OBJECT(btn), "punct"));
                                     if (p) self->onPunctPressed(p);
                                 }),
                                 this);
                gtk_box_pack_start(GTK_BOX(cand_bar_), b, TRUE, TRUE, 0);
            }

            gtk_box_pack_start(GTK_BOX(cand_bar_), makeArrowButton("←", KEY_LEFT, true), TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(cand_bar_), makeArrowButton("→", KEY_RIGHT, true), TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(cand_bar_), makeArrowButton("↑", KEY_UP, true), TRUE, TRUE, 0);
            gtk_box_pack_start(GTK_BOX(cand_bar_), makeArrowButton("↓", KEY_DOWN, true), TRUE, TRUE, 0);

            GtkWidget* term_btn = makeKeyButton(
                "终端", "cand-nav",
                G_CALLBACK(+[](GtkButton*, gpointer data) {
                    static_cast<KeyboardUI*>(data)->switchLayer(KeyboardLayer::TERM);
                }),
                this, false);
            gtk_box_pack_start(GTK_BOX(cand_bar_), term_btn, FALSE, FALSE, 1);

            GtkWidget* hide_btn = makeKeyButton("⌄", "cand-nav",
                                                G_CALLBACK(+[](GtkButton*, gpointer data) {
                                                    auto* self = static_cast<KeyboardUI*>(data);
                                                    self->onDbusSetVisible(false);
                                                }),
                                                this, false);
            gtk_box_pack_start(GTK_BOX(cand_bar_), hide_btn, FALSE, FALSE, 1);
        }
    }

    if (visible_) {
        gtk_widget_show_all(cand_bar_);
    }
}

void KeyboardUI::rebuildKeyArea() {
    updateThemeClass();
    clearContainer(key_area_);

    if (expanded_cands_ && engine_.hasPreedit()) {
        buildExpandedCandidates();
    } else {
        switch (layer_) {
            case KeyboardLayer::CN:
                buildCnLayer();
                break;
            case KeyboardLayer::EN:
                buildEnLayer();
                break;
            case KeyboardLayer::SYM_CN:
                buildSymLayer(true);
                break;
            case KeyboardLayer::SYM_EN:
                buildSymLayer(false);
                break;
            case KeyboardLayer::TERM:
                buildTermLayer();
                break;
        }
    }

    if (visible_) {
        gtk_widget_show_all(key_area_);
    }
}

void KeyboardUI::buildExpandedCandidates() {
    const auto& cands = engine_.candidates();
    constexpr size_t kCols = 5;
    constexpr size_t kRows = 3;
    constexpr size_t kPerPage = kCols * kRows;

    size_t total_pages = cands.empty() ? 1 : (cands.size() + kPerPage - 1) / kPerPage;
    if (cand_page_ >= total_pages) cand_page_ = 0;

    size_t base = cand_page_ * kPerPage;
    for (size_t r = 0; r < kRows; ++r) {
        GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
        gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
        for (size_t c = 0; c < kCols; ++c) {
            size_t idx = base + r * kCols + c;
            if (idx < cands.size()) {
                GtkWidget* b = gtk_button_new_with_label(cands[idx].text.c_str());
                gtk_widget_set_can_focus(b, FALSE);
                gtk_style_context_add_class(gtk_widget_get_style_context(b), "cand-grid-btn");
                attachHaptic(b);
                g_object_set_data(G_OBJECT(b), "cand-idx", GSIZE_TO_POINTER(idx));
                g_signal_connect(b, "clicked",
                                 G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                                     auto* self = static_cast<KeyboardUI*>(data);
                                     size_t ci = GPOINTER_TO_SIZE(
                                         g_object_get_data(G_OBJECT(btn), "cand-idx"));
                                     self->onCandidateSelected(ci);
                                 }),
                                 this);
                gtk_box_pack_start(GTK_BOX(row), b, TRUE, TRUE, 0);
            } else {
                GtkWidget* spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
                gtk_box_pack_start(GTK_BOX(row), spacer, TRUE, TRUE, 0);
            }
        }
        gtk_box_pack_start(GTK_BOX(key_area_), row, TRUE, TRUE, 0);
    }

    // Bottom navigation row
    GtkWidget* nav = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    GtkWidget* prev = makeKeyButton("◀ 上一页", "key-fn",
                                    G_CALLBACK(+[](GtkButton*, gpointer data) {
                                        auto* self = static_cast<KeyboardUI*>(data);
                                        if (self->cand_page_ > 0) --self->cand_page_;
                                        self->rebuildKeyArea();
                                    }),
                                    this);
    gtk_widget_set_sensitive(prev, cand_page_ > 0);

    GtkWidget* back = makeKeyButton("返回键盘", "key-enter",
                                    G_CALLBACK(+[](GtkButton*, gpointer data) {
                                        auto* self = static_cast<KeyboardUI*>(data);
                                        self->expanded_cands_ = false;
                                        self->cand_page_ = 0;
                                        self->rebuildTopBar();
                                        self->rebuildKeyArea();
                                    }),
                                    this);

    GtkWidget* next = makeKeyButton("下一页 ▶", "key-fn",
                                    G_CALLBACK(+[](GtkButton*, gpointer data) {
                                        auto* self = static_cast<KeyboardUI*>(data);
                                        ++self->cand_page_;
                                        self->rebuildKeyArea();
                                    }),
                                    this);
    gtk_widget_set_sensitive(next, (cand_page_ + 1) < total_pages);

    gtk_box_pack_start(GTK_BOX(nav), prev, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(nav), back, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(nav), next, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(key_area_), nav, FALSE, FALSE, 0);
}

void KeyboardUI::buildCnLayer() {
    auto addLetterRow = [&](const char* letters, bool pad_sides) {
        GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        if (pad_sides) {
            gtk_widget_set_margin_start(row, 16);
            gtk_widget_set_margin_end(row, 16);
        }
        gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
        for (const char* p = letters; *p; ++p) {
            char ch = *p;
            std::string lbl(1, ch);
            GtkWidget* b = gtk_button_new_with_label(lbl.c_str());
            gtk_widget_set_can_focus(b, FALSE);
            gtk_style_context_add_class(gtk_widget_get_style_context(b), "key-char");
            attachHaptic(b);
            g_object_set_data(G_OBJECT(b), "ch", GINT_TO_POINTER(static_cast<int>(ch)));
            g_signal_connect(b, "clicked",
                             G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                                 auto* self = static_cast<KeyboardUI*>(data);
                                 char c = static_cast<char>(
                                     GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "ch")));
                                 self->onPinyinLetter(c);
                             }),
                             this);
            gtk_box_pack_start(GTK_BOX(row), b, TRUE, TRUE, 0);
        }
        gtk_box_pack_start(GTK_BOX(key_area_), row, FALSE, FALSE, 0);
    };

    addLetterRow("qwertyuiop", false);
    addLetterRow("asdfghjkl", true);

    // Row 3: 分词(') + zxcvbnm + ⌫
    GtkWidget* row3 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget* sep_btn = makeKeyButton("分词", "key-fn",
                                       G_CALLBACK(+[](GtkButton*, gpointer data) {
                                           auto* self = static_cast<KeyboardUI*>(data);
                                           self->onPinyinLetter('\'');
                                       }),
                                       this);
    gtk_box_pack_start(GTK_BOX(row3), sep_btn, TRUE, TRUE, 0);

    for (const char* p = "zxcvbnm"; *p; ++p) {
        char ch = *p;
        GtkWidget* b = gtk_button_new_with_label(std::string(1, ch).c_str());
        gtk_widget_set_can_focus(b, FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(b), "key-char");
        attachHaptic(b);
        g_object_set_data(G_OBJECT(b), "ch", GINT_TO_POINTER(static_cast<int>(ch)));
        g_signal_connect(b, "clicked",
                         G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                             auto* self = static_cast<KeyboardUI*>(data);
                             char c = static_cast<char>(
                                 GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "ch")));
                             self->onPinyinLetter(c);
                         }),
                         this);
        gtk_box_pack_start(GTK_BOX(row3), b, TRUE, TRUE, 0);
    }

    GtkWidget* bs_btn = makeBackspaceButton();
    gtk_box_pack_start(GTK_BOX(row3), bs_btn, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(key_area_), row3, FALSE, FALSE, 0);

    // Row 4: 123 | 中/EN | ， | 空格(拼音) | 。 | ↵
    GtkWidget* row4 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget* sym_btn = makeKeyButton("123", "key-fn",
                                       G_CALLBACK(+[](GtkButton*, gpointer data) {
                                           static_cast<KeyboardUI*>(data)->switchLayer(KeyboardLayer::SYM_CN);
                                       }),
                                       this, false);
    GtkWidget* lang_btn = makeKeyButton("中/EN", "key-fn",
                                        G_CALLBACK(+[](GtkButton*, gpointer data) {
                                            static_cast<KeyboardUI*>(data)->toggleCnEn();
                                        }),
                                        this, false);
    GtkWidget* comma_btn = makeKeyButton("，", "key-char",
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onPunctPressed("，");
                                         }),
                                         this, false);
    GtkWidget* space_btn = makeKeyButton("搜狗拼音", "key-space",
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onSpacePressed();
                                         }),
                                         this, true);
    GtkWidget* dot_btn = makeKeyButton("。", "key-char",
                                       G_CALLBACK(+[](GtkButton*, gpointer data) {
                                           static_cast<KeyboardUI*>(data)->onPunctPressed("。");
                                       }),
                                       this, false);
    GtkWidget* enter_btn = makeKeyButton("↵", "key-enter",
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onEnterPressed();
                                         }),
                                         this, false);

    gtk_widget_set_size_request(sym_btn, 52, -1);
    gtk_widget_set_size_request(lang_btn, 62, -1);
    gtk_widget_set_size_request(comma_btn, 40, -1);
    gtk_widget_set_size_request(dot_btn, 40, -1);
    gtk_widget_set_size_request(enter_btn, 64, -1);

    gtk_box_pack_start(GTK_BOX(row4), sym_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), lang_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), comma_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), space_btn, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row4), dot_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), enter_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(key_area_), row4, FALSE, FALSE, 0);
}

void KeyboardUI::buildEnLayer() {
    // TWRP-inspired English QWERTY keyboard with top-right long-press hints (digits & symbols)
    bool upper = shift_once_ || caps_lock_;

    auto addTwrpRow = [&](const char* letters, const char* hints, bool pad_sides) {
        GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        if (pad_sides) {
            gtk_widget_set_margin_start(row, 14);
            gtk_widget_set_margin_end(row, 14);
        }
        gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
        for (size_t i = 0; letters[i] != '\0'; ++i) {
            char ch = upper ? static_cast<char>(std::toupper(static_cast<unsigned char>(letters[i])))
                            : letters[i];
            char sec = (hints && hints[i] != '\0') ? hints[i] : '\0';
            GtkWidget* b = makeTwrpDualKey(ch, sec, true);
            gtk_box_pack_start(GTK_BOX(row), b, TRUE, TRUE, 0);
        }
        gtk_box_pack_start(GTK_BOX(key_area_), row, FALSE, FALSE, 0);
    };

    // Row 1: q¹ w² e³ r⁴ t⁵ y⁶ u⁷ i⁸ o⁹ p⁰
    addTwrpRow("qwertyuiop", "1234567890", false);
    // Row 2: a@ s# d$ f% g& h- j+ k( l)
    addTwrpRow("asdfghjkl", "@#$%&-+()", true);

    // Row 3: Shift + z_ x/ c\ v: b; n' m" + Backspace
    GtkWidget* row3 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    std::string shift_lbl = caps_lock_ ? "⇪" : "⇧";
    std::string shift_css = (shift_once_ || caps_lock_) ? "twrp-fn-active" : "twrp-fn";
    GtkWidget* shift_btn = makeKeyButton(shift_lbl, shift_css,
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             auto* self = static_cast<KeyboardUI*>(data);
                                             if (self->caps_lock_) {
                                                 self->caps_lock_ = false;
                                                 self->shift_once_ = false;
                                             } else if (self->shift_once_) {
                                                 self->shift_once_ = false;
                                                 self->caps_lock_ = true;
                                             } else {
                                                 self->shift_once_ = true;
                                             }
                                             self->rebuildTopBar();
                                             self->rebuildKeyArea();
                                         }),
                                         this, false);
    gtk_widget_set_size_request(shift_btn, 58, -1);
    gtk_box_pack_start(GTK_BOX(row3), shift_btn, FALSE, FALSE, 0);

    const char* row3_letters = "zxcvbnm";
    const char* row3_hints   = "_/\\:;'\"";
    GtkWidget* mid_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_set_homogeneous(GTK_BOX(mid_box), TRUE);
    for (size_t i = 0; row3_letters[i] != '\0'; ++i) {
        char ch = upper ? static_cast<char>(std::toupper(static_cast<unsigned char>(row3_letters[i])))
                        : row3_letters[i];
        GtkWidget* b = makeTwrpDualKey(ch, row3_hints[i], true);
        gtk_box_pack_start(GTK_BOX(mid_box), b, TRUE, TRUE, 0);
    }
    gtk_box_pack_start(GTK_BOX(row3), mid_box, TRUE, TRUE, 0);

    GtkWidget* bs_btn = makeBackspaceButton("twrp-fn");
    gtk_widget_set_hexpand(bs_btn, FALSE);
    gtk_widget_set_size_request(bs_btn, 58, -1);
    gtk_box_pack_start(GTK_BOX(row3), bs_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(key_area_), row3, FALSE, FALSE, 0);

    // Row 4 (TWRP Vim/Emacs bottom row): ?123 | EN/中 | :; | SPACE | /? | ,! | .- | ↵
    GtkWidget* row4 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget* sym_btn = makeKeyButton("?123", "twrp-fn",
                                       G_CALLBACK(+[](GtkButton*, gpointer data) {
                                           static_cast<KeyboardUI*>(data)->switchLayer(KeyboardLayer::SYM_EN);
                                       }),
                                       this, false);
    GtkWidget* lang_btn = makeKeyButton("EN/中", "twrp-fn",
                                        G_CALLBACK(+[](GtkButton*, gpointer data) {
                                            static_cast<KeyboardUI*>(data)->toggleCnEn();
                                        }),
                                        this, false);
    GtkWidget* colon_btn = makeTwrpDualKey(':', ';', false);
    GtkWidget* space_btn = makeKeyButton("SPACE", "twrp-space",
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onSpacePressed();
                                         }),
                                         this, true);
    GtkWidget* slash_btn = makeTwrpDualKey('/', '?', false);
    GtkWidget* comma_btn = makeTwrpDualKey(',', '!', false);
    GtkWidget* dot_btn = makeTwrpDualKey('.', '-', false);
    GtkWidget* enter_btn = makeKeyButton("↵", "twrp-enter",
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onEnterPressed();
                                         }),
                                         this, false);

    gtk_widget_set_size_request(sym_btn, 46, -1);
    gtk_widget_set_size_request(lang_btn, 48, -1);
    gtk_widget_set_size_request(colon_btn, 42, -1);
    gtk_widget_set_size_request(slash_btn, 40, -1);
    gtk_widget_set_size_request(comma_btn, 38, -1);
    gtk_widget_set_size_request(dot_btn, 38, -1);
    gtk_widget_set_size_request(enter_btn, 56, -1);

    gtk_box_pack_start(GTK_BOX(row4), sym_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), lang_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), colon_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), space_btn, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row4), slash_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), comma_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), dot_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), enter_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(key_area_), row4, FALSE, FALSE, 0);
}

void KeyboardUI::buildSymLayer(bool cn_punct) {
    bool twrp = !cn_punct;
    const char* char_css  = twrp ? "twrp-key"   : "key-char";
    const char* fn_css    = twrp ? "twrp-fn"    : "key-fn";
    const char* space_css = twrp ? "twrp-space" : "key-space";
    const char* enter_css = twrp ? "twrp-enter" : "key-enter";

    if (cn_punct) {
        auto addStrRow = [&](const std::vector<std::string>& items, bool add_bs) {
            GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
            gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
            for (const auto& s : items) {
                GtkWidget* b = gtk_button_new_with_label(s.c_str());
                gtk_widget_set_can_focus(b, FALSE);
                gtk_style_context_add_class(gtk_widget_get_style_context(b), char_css);
                attachHaptic(b);
                g_object_set_data_full(G_OBJECT(b), "sym", g_strdup(s.c_str()), g_free);
                g_signal_connect(b, "clicked",
                                 G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                                     auto* self = static_cast<KeyboardUI*>(data);
                                     const char* sym = static_cast<const char*>(
                                         g_object_get_data(G_OBJECT(btn), "sym"));
                                     if (sym) self->onPunctPressed(sym);
                                 }),
                                 this);
                gtk_box_pack_start(GTK_BOX(row), b, TRUE, TRUE, 0);
            }
            if (add_bs) {
                GtkWidget* bs = makeBackspaceButton(fn_css);
                gtk_box_pack_start(GTK_BOX(row), bs, TRUE, TRUE, 0);
            }
            gtk_box_pack_start(GTK_BOX(key_area_), row, FALSE, FALSE, 0);
        };

        addStrRow({"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"}, false);
        addStrRow({"，", "。", "？", "！", "：", "；", "“", "”", "（", "）"}, false);
        addStrRow({"【", "】", "《", "》", "、", "—", "…", "~", "@"}, true);
    } else {
        // TWRP English Symbol layer: full 32 ASCII symbols via dual keys, all Ctrl/Alt aware!
        auto addDualSymRow = [&](const char* primary, const char* secondary, bool add_bs) {
            GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
            gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
            for (size_t i = 0; primary[i] != '\0'; ++i) {
                char sec = (secondary && secondary[i] != '\0') ? secondary[i] : '\0';
                GtkWidget* b = makeTwrpDualKey(primary[i], sec, true);
                gtk_box_pack_start(GTK_BOX(row), b, TRUE, TRUE, 0);
            }
            if (add_bs) {
                GtkWidget* bs = makeBackspaceButton(fn_css);
                gtk_box_pack_start(GTK_BOX(row), bs, TRUE, TRUE, 0);
            }
            gtk_box_pack_start(GTK_BOX(key_area_), row, FALSE, FALSE, 0);
        };

        // Row 1: 1! 2@ 3# 4$ 5% 6^ 7& 8* 9( 0)
        addDualSymRow("1234567890", "!@#$%^&*()", false);
        // Row 2: -_ =+ [{ ]} \| :; '" ,< .> /?
        addDualSymRow("-=[]\\:',./", "_+{}|;\"<>?", false);
        // Row 3: ~` !@ $# %^ &* () {} _+ |; + ⌫
        addDualSymRow("~!$%&({_|", "`@#^*)}+;", true);
    }

    GtkWidget* row4 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget* back_btn = makeKeyButton(cn_mode_ ? "拼音" : "ABC", fn_css,
                                        G_CALLBACK(+[](GtkButton*, gpointer data) {
                                            auto* self = static_cast<KeyboardUI*>(data);
                                            self->switchLayer(self->cn_mode_ ? KeyboardLayer::CN : KeyboardLayer::EN);
                                        }),
                                        this, false);
    GtkWidget* more_btn = makeKeyButton(cn_punct ? "英符" : "中符", fn_css,
                                        G_CALLBACK(+[](GtkButton*, gpointer data) {
                                            auto* self = static_cast<KeyboardUI*>(data);
                                            self->switchLayer(self->layer_ == KeyboardLayer::SYM_CN
                                                                  ? KeyboardLayer::SYM_EN
                                                                  : KeyboardLayer::SYM_CN);
                                        }),
                                        this, false);
    GtkWidget* space_btn = makeKeyButton(twrp ? "SPACE" : "空格", space_css,
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onSpacePressed();
                                         }),
                                         this, true);
    GtkWidget* enter_btn = makeKeyButton("↵", enter_css,
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onEnterPressed();
                                         }),
                                         this, false);

    gtk_widget_set_size_request(back_btn, 54, -1);
    gtk_widget_set_size_request(more_btn, 52, -1);
    gtk_widget_set_size_request(enter_btn, 62, -1);

    gtk_box_pack_start(GTK_BOX(row4), back_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), more_btn, FALSE, FALSE, 0);
    if (twrp) {
        GtkWidget* colon_btn = makeTwrpDualKey(':', ';', false);
        GtkWidget* lt_btn    = makeTwrpDualKey('<', '>', false);
        GtkWidget* slash_btn = makeTwrpDualKey('/', '\\', false);
        gtk_widget_set_size_request(colon_btn, 42, -1);
        gtk_widget_set_size_request(lt_btn, 40, -1);
        gtk_widget_set_size_request(slash_btn, 40, -1);
        gtk_box_pack_start(GTK_BOX(row4), colon_btn, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row4), space_btn, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(row4), lt_btn, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row4), slash_btn, FALSE, FALSE, 0);
    } else {
        gtk_box_pack_start(GTK_BOX(row4), space_btn, TRUE, TRUE, 0);
    }
    gtk_box_pack_start(GTK_BOX(row4), enter_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(key_area_), row4, FALSE, FALSE, 0);
}

void KeyboardUI::buildTermLayer() {
    auto addRawKey = [&](GtkWidget* row, const std::string& label, uint32_t keycode,
                         uint32_t fixed_mods, const std::string& css = "key-fn") {
        GtkWidget* b = gtk_button_new_with_label(label.c_str());
        gtk_widget_set_can_focus(b, FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(b), css.c_str());
        attachHaptic(b);
        g_object_set_data(G_OBJECT(b), "kc", GUINT_TO_POINTER(keycode));
        g_object_set_data(G_OBJECT(b), "mods", GUINT_TO_POINTER(fixed_mods));
        g_signal_connect(b, "clicked",
                         G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                             auto* self = static_cast<KeyboardUI*>(data);
                             uint32_t kc = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "kc"));
                             uint32_t m = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "mods"));
                             self->onRawControlKey(kc, m);
                         }),
                         this);
        gtk_box_pack_start(GTK_BOX(row), b, TRUE, TRUE, 0);
    };

    // Row 1: Esc Tab Ctrl Alt Home End ↑ PgUp
    GtkWidget* r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_set_homogeneous(GTK_BOX(r1), TRUE);
    addRawKey(r1, "Esc", KEY_ESC, MOD_NONE);
    addRawKey(r1, "Tab", KEY_TAB, MOD_NONE);

    GtkWidget* ctrl_btn = makeKeyButton("Ctrl", ctrl_sticky_ ? "key-fn-active" : "key-fn",
                                        G_CALLBACK(+[](GtkButton*, gpointer data) {
                                            auto* self = static_cast<KeyboardUI*>(data);
                                            self->ctrl_sticky_ = !self->ctrl_sticky_;
                                            self->rebuildTopBar();
                                            self->rebuildKeyArea();
                                        }),
                                        this);
    gtk_box_pack_start(GTK_BOX(r1), ctrl_btn, TRUE, TRUE, 0);

    GtkWidget* alt_btn = makeKeyButton("Alt", alt_sticky_ ? "key-fn-active" : "key-fn",
                                       G_CALLBACK(+[](GtkButton*, gpointer data) {
                                           auto* self = static_cast<KeyboardUI*>(data);
                                           self->alt_sticky_ = !self->alt_sticky_;
                                           self->rebuildTopBar();
                                           self->rebuildKeyArea();
                                       }),
                                       this);
    gtk_box_pack_start(GTK_BOX(r1), alt_btn, TRUE, TRUE, 0);

    addRawKey(r1, "Home", KEY_HOME, MOD_NONE);
    addRawKey(r1, "End", KEY_END, MOD_NONE);
    gtk_box_pack_start(GTK_BOX(r1), makeArrowButton("↑", KEY_UP, true), TRUE, TRUE, 0);
    addRawKey(r1, "PgUp", KEY_PAGEUP, MOD_NONE);
    gtk_box_pack_start(GTK_BOX(key_area_), r1, FALSE, FALSE, 0);

    // Row 2: ^C ^V ^Z ^D ← ↓ → PgDn
    GtkWidget* r2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_set_homogeneous(GTK_BOX(r2), TRUE);
    addRawKey(r2, "^C", KEY_C, MOD_CTRL);
    addRawKey(r2, "^V", KEY_V, MOD_CTRL);
    addRawKey(r2, "^Z", KEY_Z, MOD_CTRL);
    addRawKey(r2, "^D", KEY_D, MOD_CTRL);
    gtk_box_pack_start(GTK_BOX(r2), makeArrowButton("←", KEY_LEFT, true), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(r2), makeArrowButton("↓", KEY_DOWN, true), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(r2), makeArrowButton("→", KEY_RIGHT, true), TRUE, TRUE, 0);
    addRawKey(r2, "PgDn", KEY_PAGEDOWN, MOD_NONE);
    gtk_box_pack_start(GTK_BOX(key_area_), r2, FALSE, FALSE, 0);

    // Row 3: / - _ | ~ : ; ` ⌫
    GtkWidget* r3 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_set_homogeneous(GTK_BOX(r3), TRUE);
    for (const char* p = "/-_|~:;`"; *p; ++p) {
        char ch = *p;
        GtkWidget* b = gtk_button_new_with_label(std::string(1, ch).c_str());
        gtk_widget_set_can_focus(b, FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(b), "key-char");
        attachHaptic(b);
        g_object_set_data(G_OBJECT(b), "ch", GINT_TO_POINTER(static_cast<int>(ch)));
        g_signal_connect(b, "clicked",
                         G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                             auto* self = static_cast<KeyboardUI*>(data);
                             char c = static_cast<char>(
                                 GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "ch")));
                             self->onEnglishLetter(c);
                         }),
                         this);
        gtk_box_pack_start(GTK_BOX(r3), b, TRUE, TRUE, 0);
    }
    GtkWidget* bs = makeBackspaceButton();
    gtk_box_pack_start(GTK_BOX(r3), bs, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(key_area_), r3, FALSE, FALSE, 0);

    // Row 4: 拼音 | ABC | Space | ↵
    GtkWidget* r4 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget* back = makeKeyButton("拼音", "key-fn",
                                    G_CALLBACK(+[](GtkButton*, gpointer data) {
                                        auto* self = static_cast<KeyboardUI*>(data);
                                        self->cn_mode_ = true;
                                        self->switchLayer(KeyboardLayer::CN);
                                    }),
                                    this, false);
    GtkWidget* en = makeKeyButton("ABC", "key-fn",
                                  G_CALLBACK(+[](GtkButton*, gpointer data) {
                                      auto* self = static_cast<KeyboardUI*>(data);
                                      self->cn_mode_ = false;
                                      self->switchLayer(KeyboardLayer::EN);
                                  }),
                                  this, false);
    GtkWidget* sp = makeKeyButton("Space", "key-space",
                                  G_CALLBACK(+[](GtkButton*, gpointer data) {
                                      static_cast<KeyboardUI*>(data)->onSpacePressed();
                                  }),
                                  this, true);
    GtkWidget* ent = makeKeyButton("↵", "key-enter",
                                   G_CALLBACK(+[](GtkButton*, gpointer data) {
                                       static_cast<KeyboardUI*>(data)->onEnterPressed();
                                   }),
                                   this, false);

    gtk_widget_set_size_request(back, 64, -1);
    gtk_widget_set_size_request(en, 64, -1);
    gtk_widget_set_size_request(ent, 68, -1);

    gtk_box_pack_start(GTK_BOX(r4), back, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(r4), en, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(r4), sp, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(r4), ent, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(key_area_), r4, FALSE, FALSE, 0);
}

void KeyboardUI::onPinyinLetter(char c) {
    if (ctrl_sticky_ || alt_sticky_) {
        uint32_t mods = (ctrl_sticky_ ? static_cast<uint32_t>(MOD_CTRL) : 0u) | (alt_sticky_ ? static_cast<uint32_t>(MOD_ALT) : 0u);
        bridge_.sendAsciiChar(c, mods);
        ctrl_sticky_ = false;
        alt_sticky_ = false;
        rebuildTopBar();
        return;
    }
    engine_.pushChar(c);
    cand_page_ = 0;
    rebuildTopBar();
    if (expanded_cands_) rebuildKeyArea();
}

void KeyboardUI::onEnglishLetter(char c) {
    uint32_t mods = (ctrl_sticky_ ? static_cast<uint32_t>(MOD_CTRL) : 0u) | (alt_sticky_ ? static_cast<uint32_t>(MOD_ALT) : 0u);
    bridge_.sendAsciiChar(c, mods);

    bool need_key_rebuild = false;
    bool need_bar_rebuild = false;
    if (shift_once_) {
        shift_once_ = false;
        need_key_rebuild = true;
        need_bar_rebuild = true;
    }
    if (ctrl_sticky_ || alt_sticky_) {
        ctrl_sticky_ = false;
        alt_sticky_ = false;
        need_key_rebuild = true;
        need_bar_rebuild = true;
    }
    if (need_bar_rebuild) rebuildTopBar();
    if (need_key_rebuild) rebuildKeyArea();
}

void KeyboardUI::onArrowKey(uint32_t evdev_keycode) {
    uint32_t mods = MOD_NONE;
    if (ctrl_sticky_) mods |= MOD_CTRL;
    if (alt_sticky_) mods |= MOD_ALT;
    if (shift_once_) mods |= MOD_SHIFT;

    bridge_.sendKey(evdev_keycode, mods);

    if (mods != MOD_NONE) {
        stopKeyRepeat();
        ctrl_sticky_ = false;
        alt_sticky_ = false;
        shift_once_ = false;
        rebuildTopBar();
        rebuildKeyArea();
    }
}

void KeyboardUI::onRawControlKey(uint32_t evdev_keycode, uint32_t fixed_mods) {
    uint32_t mods = fixed_mods;
    if (ctrl_sticky_) mods |= MOD_CTRL;
    if (alt_sticky_) mods |= MOD_ALT;
    if (shift_once_) mods |= MOD_SHIFT;

    bridge_.sendKey(evdev_keycode, mods);

    if (ctrl_sticky_ || alt_sticky_ || shift_once_) {
        ctrl_sticky_ = false;
        alt_sticky_ = false;
        shift_once_ = false;
        rebuildTopBar();
        rebuildKeyArea();
    }
}

void KeyboardUI::onSpacePressed() {
    if (engine_.hasPreedit()) {
        if (!engine_.candidates().empty()) {
            onCandidateSelected(0);
        } else {
            std::string raw = engine_.commitRaw();
            bridge_.commitText(raw);
            bool was_expanded = expanded_cands_;
            expanded_cands_ = false;
            cand_page_ = 0;
            rebuildTopBar();
            if (was_expanded) rebuildKeyArea();
        }
        return;
    }
    uint32_t mods = (ctrl_sticky_ ? static_cast<uint32_t>(MOD_CTRL) : 0u) |
                    (alt_sticky_ ? static_cast<uint32_t>(MOD_ALT) : 0u);
    bridge_.sendAsciiChar(' ', mods);
    if (mods != MOD_NONE) {
        ctrl_sticky_ = false;
        alt_sticky_ = false;
        rebuildTopBar();
        rebuildKeyArea();
    }
}

void KeyboardUI::onEnterPressed() {
    if (engine_.hasPreedit()) {
        // Like Sogou: Enter commits the raw English/pinyin string
        std::string raw = engine_.commitRaw();
        bridge_.commitText(raw);
        bool was_expanded = expanded_cands_;
        expanded_cands_ = false;
        cand_page_ = 0;
        rebuildTopBar();
        if (was_expanded) rebuildKeyArea();
        return;
    }
    uint32_t mods = (ctrl_sticky_ ? static_cast<uint32_t>(MOD_CTRL) : 0u) |
                    (alt_sticky_ ? static_cast<uint32_t>(MOD_ALT) : 0u) |
                    (shift_once_ ? static_cast<uint32_t>(MOD_SHIFT) : 0u);
    bridge_.sendKey(KEY_ENTER, mods);
    if (mods != MOD_NONE) {
        ctrl_sticky_ = false;
        alt_sticky_ = false;
        shift_once_ = false;
        rebuildTopBar();
        rebuildKeyArea();
    }
}

void KeyboardUI::onBackspaceStep() {
    if (engine_.hasPreedit()) {
        engine_.backspace();
        cand_page_ = 0;
        if (!engine_.hasPreedit()) {
            // Stop repeat at the end of pinyin so it never bleeds into committed text
            stopKeyRepeat();
            if (expanded_cands_) {
                expanded_cands_ = false;
                rebuildKeyArea();
            }
        } else if (expanded_cands_) {
            rebuildKeyArea();
        }
        rebuildTopBar();
        return;
    }
    if (!engine_.predictions().empty()) {
        engine_.clearPredictions();
        rebuildTopBar();
    }
    uint32_t mods = (ctrl_sticky_ ? static_cast<uint32_t>(MOD_CTRL) : 0u) |
                    (alt_sticky_ ? static_cast<uint32_t>(MOD_ALT) : 0u);
    bridge_.sendKey(KEY_BACKSPACE, mods);
    if (mods != MOD_NONE) {
        stopKeyRepeat();
        ctrl_sticky_ = false;
        alt_sticky_ = false;
        rebuildTopBar();
        rebuildKeyArea();
    }
}

void KeyboardUI::onPunctPressed(const std::string& punct) {
    if (engine_.hasPreedit()) {
        if (!engine_.candidates().empty()) {
            std::string committed = engine_.chooseCandidate(0);
            if (!committed.empty()) {
                bridge_.commitText(committed);
            } else {
                // Force commit remaining if partial
                std::string rest = engine_.commitRaw();
                bridge_.commitText(rest);
            }
        } else {
            std::string raw = engine_.commitRaw();
            bridge_.commitText(raw);
        }
        bool was_expanded = expanded_cands_;
        expanded_cands_ = false;
        cand_page_ = 0;
        if (was_expanded) rebuildKeyArea();
    }
    engine_.clearPredictions();
    bridge_.commitText(punct);
    rebuildTopBar();
}

void KeyboardUI::onCandidateSelected(size_t global_index) {
    std::string committed = engine_.chooseCandidate(global_index);
    cand_page_ = 0;
    if (!committed.empty()) {
        bridge_.commitText(committed);
        if (expanded_cands_) {
            expanded_cands_ = false;
            rebuildKeyArea();
        }
    } else if (expanded_cands_) {
        rebuildKeyArea();
    }
    rebuildTopBar();
}

void KeyboardUI::onPredictionSelected(const std::string& word) {
    bridge_.commitText(word);
    engine_.updatePredictions(word);
    rebuildTopBar();
}

void KeyboardUI::onClearPreedit() {
    engine_.clear();
    bool was_expanded = expanded_cands_;
    expanded_cands_ = false;
    cand_page_ = 0;
    rebuildTopBar();
    if (was_expanded) rebuildKeyArea();
}

void KeyboardUI::switchLayer(KeyboardLayer layer) {
    if (engine_.hasPreedit() && layer != KeyboardLayer::CN) {
        std::string raw = engine_.commitRaw();
        bridge_.commitText(raw);
    }
    expanded_cands_ = false;
    cand_page_ = 0;
    layer_ = layer;
    rebuildTopBar();
    rebuildKeyArea();
}

void KeyboardUI::toggleCnEn() {
    if (engine_.hasPreedit()) {
        std::string raw = engine_.commitRaw();
        bridge_.commitText(raw);
    }
    cn_mode_ = !cn_mode_;
    engine_.clearPredictions();
    switchLayer(cn_mode_ ? KeyboardLayer::CN : KeyboardLayer::EN);
}

void KeyboardUI::stopKeyRepeat() {
    if (repeat_timer_) {
        g_source_remove(repeat_timer_);
        repeat_timer_ = 0;
    }
    repeat_gesture_ = nullptr;
    repeat_btn_ = nullptr;
    repeat_action_ = nullptr;
}

gboolean KeyboardUI::onKeyRepeatTimer(gpointer data) {
    auto* self = static_cast<KeyboardUI*>(data);
    if (!self->repeat_gesture_ || !gtk_gesture_is_active(self->repeat_gesture_) || !self->repeat_action_) {
        self->stopKeyRepeat();
        return G_SOURCE_REMOVE;
    }
    auto action = self->repeat_action_;
    self->vibrateKey(HapticKind::KeyTick);
    action();
    return self->repeat_timer_ ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
}

} // namespace sogou_ime
