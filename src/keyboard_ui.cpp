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
    stopBackspaceRepeat();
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
    g_signal_connect_swapped(clear_preedit_btn_, "clicked",
                             G_CALLBACK(+[](KeyboardUI* self) { self->onClearPreedit(); }), this);

    GtkWidget* switch_sys_btn = gtk_button_new_with_label("⇄系统键盘");
    gtk_widget_set_can_focus(switch_sys_btn, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(switch_sys_btn), "preedit-clear");
    g_signal_connect(switch_sys_btn, "clicked",
                     G_CALLBACK(+[](GtkButton*, gpointer data) {
                         auto* self = static_cast<KeyboardUI*>(data);
                         self->hideKeyboard();
                         g_spawn_command_line_async("/usr/local/bin/sogou-phosh-switch stevia", nullptr);
                     }),
                     this);

    gtk_box_pack_end(GTK_BOX(preedit_row_), switch_sys_btn, FALSE, FALSE, 2);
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
    stopBackspaceRepeat();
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

GtkWidget* KeyboardUI::makeKeyButton(const std::string& label,
                                     const std::string& css_class,
                                     GCallback callback,
                                     gpointer user_data,
                                     bool expand) {
    GtkWidget* btn = gtk_button_new_with_label(label.c_str());
    gtk_widget_set_can_focus(btn, FALSE);
    gtk_widget_set_hexpand(btn, expand ? TRUE : FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), css_class.c_str());
    if (callback) {
        g_signal_connect(btn, "clicked", callback, user_data);
    }
    return btn;
}

GtkWidget* KeyboardUI::makeBackspaceButton() {
    GtkWidget* btn = makeKeyButton("⌫", "key-fn", nullptr, this);

    // Single tap: guaranteed exactly 1 backspace step via "clicked"
    g_signal_connect(btn, "clicked",
                     G_CALLBACK(+[](GtkButton*, gpointer data) {
                         auto* self = static_cast<KeyboardUI*>(data);
                         if (self->bs_long_pressed_) {
                             self->bs_long_pressed_ = false;
                             return;
                         }
                         self->onBackspaceStep();
                     }),
                     this);

    // Safe touch/mouse long-press repeat via GtkGestureLongPress
    GtkGesture* lp = gtk_gesture_long_press_new(btn);
    g_object_set_data_full(G_OBJECT(btn), "bs-lp-gesture", lp, g_object_unref);
    g_signal_connect(lp, "pressed",
                     G_CALLBACK(+[](GtkGestureLongPress* g, gdouble, gdouble, gpointer data) {
                         auto* self = static_cast<KeyboardUI*>(data);
                         self->stopBackspaceRepeat();
                         self->bs_long_press_ = GTK_GESTURE(g);
                         self->bs_long_pressed_ = true;
                         self->onBackspaceStep();
                         self->bs_repeat_timer_ = g_timeout_add(85, onBackspaceRepeatTimer, self);
                     }),
                     this);
    g_signal_connect(lp, "end",
                     G_CALLBACK(+[](GtkGesture*, GdkEventSequence*, gpointer data) {
                         static_cast<KeyboardUI*>(data)->stopBackspaceRepeat();
                     }),
                     this);
    g_signal_connect(lp, "cancelled",
                     G_CALLBACK(+[](GtkGestureLongPress*, gpointer data) {
                         static_cast<KeyboardUI*>(data)->stopBackspaceRepeat();
                     }),
                     this);
    g_signal_connect(btn, "destroy",
                     G_CALLBACK(+[](GtkWidget*, gpointer data) {
                         auto* self = static_cast<KeyboardUI*>(data);
                         self->stopBackspaceRepeat();
                         self->bs_long_press_ = nullptr;
                     }),
                     this);
    return btn;
}

void KeyboardUI::rebuildTopBar() {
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
        const char* mode_text = "搜狗拼音";
        if (layer_ == KeyboardLayer::EN) mode_text = "English";
        else if (layer_ == KeyboardLayer::SYM_CN) mode_text = "中文符号";
        else if (layer_ == KeyboardLayer::SYM_EN) mode_text = "英文符号";
        else if (layer_ == KeyboardLayer::TERM) mode_text = "终端快捷键";
        gtk_label_set_text(GTK_LABEL(preedit_label_), mode_text);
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
        } else {
            // Utility bar: quick punctuation + Term toggle + Hide keyboard
            const char* quick_puncts[] = {"，", "。", "？", "！", "、", "："};
            const char* quick_en[] = {",", ".", "?", "!", "/", "-"};
            const char** list = cn_mode_ ? quick_puncts : quick_en;
            for (int i = 0; i < 6; ++i) {
                GtkWidget* b = gtk_button_new_with_label(list[i]);
                gtk_widget_set_can_focus(b, FALSE);
                gtk_style_context_add_class(gtk_widget_get_style_context(b), "cand-btn");
                g_object_set_data_full(G_OBJECT(b), "punct", g_strdup(list[i]), g_free);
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

            GtkWidget* term_btn = makeKeyButton(
                layer_ == KeyboardLayer::TERM ? "键盘" : "终端", "cand-nav",
                G_CALLBACK(+[](GtkButton*, gpointer data) {
                    auto* self = static_cast<KeyboardUI*>(data);
                    if (self->layer_ == KeyboardLayer::TERM) {
                        self->switchLayer(self->cn_mode_ ? KeyboardLayer::CN : KeyboardLayer::EN);
                    } else {
                        self->switchLayer(KeyboardLayer::TERM);
                    }
                }),
                this, false);
            gtk_box_pack_end(GTK_BOX(cand_bar_), term_btn, FALSE, FALSE, 1);

            GtkWidget* hide_btn = makeKeyButton("⌄", "cand-nav",
                                                G_CALLBACK(+[](GtkButton*, gpointer data) {
                                                    auto* self = static_cast<KeyboardUI*>(data);
                                                    self->onDbusSetVisible(false);
                                                }),
                                                this, false);
            gtk_box_pack_end(GTK_BOX(cand_bar_), hide_btn, FALSE, FALSE, 1);
        }
    }

    if (visible_) {
        gtk_widget_show_all(cand_bar_);
    }
}

void KeyboardUI::rebuildKeyArea() {
    stopBackspaceRepeat();
    bs_long_press_ = nullptr;
    bs_long_pressed_ = false;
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
    bool upper = shift_once_ || caps_lock_;

    auto addEnRow = [&](const char* letters, bool pad_sides) {
        GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        if (pad_sides) {
            gtk_widget_set_margin_start(row, 16);
            gtk_widget_set_margin_end(row, 16);
        }
        gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
        for (const char* p = letters; *p; ++p) {
            char ch = upper ? static_cast<char>(std::toupper(static_cast<unsigned char>(*p))) : *p;
            GtkWidget* b = gtk_button_new_with_label(std::string(1, ch).c_str());
            gtk_widget_set_can_focus(b, FALSE);
            gtk_style_context_add_class(gtk_widget_get_style_context(b), "key-char");
            g_object_set_data(G_OBJECT(b), "ch", GINT_TO_POINTER(static_cast<int>(ch)));
            g_signal_connect(b, "clicked",
                             G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                                 auto* self = static_cast<KeyboardUI*>(data);
                                 char c = static_cast<char>(
                                     GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "ch")));
                                 self->onEnglishLetter(c);
                             }),
                             this);
            gtk_box_pack_start(GTK_BOX(row), b, TRUE, TRUE, 0);
        }
        gtk_box_pack_start(GTK_BOX(key_area_), row, FALSE, FALSE, 0);
    };

    addEnRow("qwertyuiop", false);
    addEnRow("asdfghjkl", true);

    // Row 3: Shift + zxcvbnm + Backspace
    GtkWidget* row3 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    std::string shift_lbl = caps_lock_ ? "⇪" : "⇧";
    std::string shift_css = (shift_once_ || caps_lock_) ? "key-fn-active" : "key-fn";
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
                                             self->rebuildKeyArea();
                                         }),
                                         this);
    gtk_box_pack_start(GTK_BOX(row3), shift_btn, TRUE, TRUE, 0);

    for (const char* p = "zxcvbnm"; *p; ++p) {
        char ch = upper ? static_cast<char>(std::toupper(static_cast<unsigned char>(*p))) : *p;
        GtkWidget* b = gtk_button_new_with_label(std::string(1, ch).c_str());
        gtk_widget_set_can_focus(b, FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(b), "key-char");
        g_object_set_data(G_OBJECT(b), "ch", GINT_TO_POINTER(static_cast<int>(ch)));
        g_signal_connect(b, "clicked",
                         G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                             auto* self = static_cast<KeyboardUI*>(data);
                             char c = static_cast<char>(
                                 GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "ch")));
                             self->onEnglishLetter(c);
                         }),
                         this);
        gtk_box_pack_start(GTK_BOX(row3), b, TRUE, TRUE, 0);
    }

    GtkWidget* bs_btn = makeBackspaceButton();
    gtk_box_pack_start(GTK_BOX(row3), bs_btn, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(key_area_), row3, FALSE, FALSE, 0);

    // Row 4: 123 | EN/中 | , | Space | . | ↵
    GtkWidget* row4 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget* sym_btn = makeKeyButton("123", "key-fn",
                                       G_CALLBACK(+[](GtkButton*, gpointer data) {
                                           static_cast<KeyboardUI*>(data)->switchLayer(KeyboardLayer::SYM_EN);
                                       }),
                                       this, false);
    GtkWidget* lang_btn = makeKeyButton("EN/中", "key-fn",
                                        G_CALLBACK(+[](GtkButton*, gpointer data) {
                                            static_cast<KeyboardUI*>(data)->toggleCnEn();
                                        }),
                                        this, false);
    GtkWidget* comma_btn = makeKeyButton(",", "key-char",
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onPunctPressed(",");
                                         }),
                                         this, false);
    GtkWidget* space_btn = makeKeyButton("English", "key-space",
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onSpacePressed();
                                         }),
                                         this, true);
    GtkWidget* dot_btn = makeKeyButton(".", "key-char",
                                       G_CALLBACK(+[](GtkButton*, gpointer data) {
                                           static_cast<KeyboardUI*>(data)->onPunctPressed(".");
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

void KeyboardUI::buildSymLayer(bool cn_punct) {
    auto addStrRow = [&](const std::vector<std::string>& items, bool add_bs) {
        GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
        for (const auto& s : items) {
            GtkWidget* b = gtk_button_new_with_label(s.c_str());
            gtk_widget_set_can_focus(b, FALSE);
            gtk_style_context_add_class(gtk_widget_get_style_context(b), "key-char");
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
            GtkWidget* bs = makeBackspaceButton();
            gtk_box_pack_start(GTK_BOX(row), bs, TRUE, TRUE, 0);
        }
        gtk_box_pack_start(GTK_BOX(key_area_), row, FALSE, FALSE, 0);
    };

    addStrRow({"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"}, false);
    if (cn_punct) {
        addStrRow({"，", "。", "？", "！", "：", "；", "“", "”", "（", "）"}, false);
        addStrRow({"【", "】", "《", "》", "、", "—", "…", "~", "@"}, true);
    } else {
        addStrRow({"@", "#", "$", "%", "^", "&", "*", "(", ")", "-"}, false);
        addStrRow({"_", "=", "+", "/", "\\", "[", "]", "'", "\""}, true);
    }

    GtkWidget* row4 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget* back_btn = makeKeyButton(cn_mode_ ? "拼音" : "ABC", "key-fn",
                                        G_CALLBACK(+[](GtkButton*, gpointer data) {
                                            auto* self = static_cast<KeyboardUI*>(data);
                                            self->switchLayer(self->cn_mode_ ? KeyboardLayer::CN : KeyboardLayer::EN);
                                        }),
                                        this, false);
    GtkWidget* more_btn = makeKeyButton(cn_punct ? "英符" : "中符", "key-fn",
                                        G_CALLBACK(+[](GtkButton*, gpointer data) {
                                            auto* self = static_cast<KeyboardUI*>(data);
                                            self->switchLayer(self->layer_ == KeyboardLayer::SYM_CN
                                                                  ? KeyboardLayer::SYM_EN
                                                                  : KeyboardLayer::SYM_CN);
                                        }),
                                        this, false);
    GtkWidget* space_btn = makeKeyButton("空格", "key-space",
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onSpacePressed();
                                         }),
                                         this, true);
    GtkWidget* enter_btn = makeKeyButton("↵", "key-enter",
                                         G_CALLBACK(+[](GtkButton*, gpointer data) {
                                             static_cast<KeyboardUI*>(data)->onEnterPressed();
                                         }),
                                         this, false);

    gtk_widget_set_size_request(back_btn, 64, -1);
    gtk_widget_set_size_request(more_btn, 64, -1);
    gtk_widget_set_size_request(enter_btn, 68, -1);

    gtk_box_pack_start(GTK_BOX(row4), back_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), more_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row4), space_btn, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row4), enter_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(key_area_), row4, FALSE, FALSE, 0);
}

void KeyboardUI::buildTermLayer() {
    auto addRawKey = [&](GtkWidget* row, const std::string& label, uint32_t keycode,
                         uint32_t fixed_mods, const std::string& css = "key-fn") {
        GtkWidget* b = gtk_button_new_with_label(label.c_str());
        gtk_widget_set_can_focus(b, FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(b), css.c_str());
        g_object_set_data(G_OBJECT(b), "kc", GUINT_TO_POINTER(keycode));
        g_object_set_data(G_OBJECT(b), "mods", GUINT_TO_POINTER(fixed_mods));
        g_signal_connect(b, "clicked",
                         G_CALLBACK(+[](GtkButton* btn, gpointer data) {
                             auto* self = static_cast<KeyboardUI*>(data);
                             uint32_t kc = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "kc"));
                             uint32_t m = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "mods"));
                             if (self->ctrl_sticky_) m |= MOD_CTRL;
                             if (self->alt_sticky_) m |= MOD_ALT;
                             self->bridge_.sendKey(kc, m);
                             if (self->ctrl_sticky_ || self->alt_sticky_) {
                                 self->ctrl_sticky_ = false;
                                 self->alt_sticky_ = false;
                                 self->rebuildKeyArea();
                             }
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
                                            self->rebuildKeyArea();
                                        }),
                                        this);
    gtk_box_pack_start(GTK_BOX(r1), ctrl_btn, TRUE, TRUE, 0);

    GtkWidget* alt_btn = makeKeyButton("Alt", alt_sticky_ ? "key-fn-active" : "key-fn",
                                       G_CALLBACK(+[](GtkButton*, gpointer data) {
                                           auto* self = static_cast<KeyboardUI*>(data);
                                           self->alt_sticky_ = !self->alt_sticky_;
                                           self->rebuildKeyArea();
                                       }),
                                       this);
    gtk_box_pack_start(GTK_BOX(r1), alt_btn, TRUE, TRUE, 0);

    addRawKey(r1, "Home", KEY_HOME, MOD_NONE);
    addRawKey(r1, "End", KEY_END, MOD_NONE);
    addRawKey(r1, "↑", KEY_UP, MOD_NONE, "key-char");
    addRawKey(r1, "PgUp", KEY_PAGEUP, MOD_NONE);
    gtk_box_pack_start(GTK_BOX(key_area_), r1, FALSE, FALSE, 0);

    // Row 2: ^C ^V ^Z ^D ← ↓ → PgDn
    GtkWidget* r2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_set_homogeneous(GTK_BOX(r2), TRUE);
    addRawKey(r2, "^C", KEY_C, MOD_CTRL);
    addRawKey(r2, "^V", KEY_V, MOD_CTRL);
    addRawKey(r2, "^Z", KEY_Z, MOD_CTRL);
    addRawKey(r2, "^D", KEY_D, MOD_CTRL);
    addRawKey(r2, "←", KEY_LEFT, MOD_NONE, "key-char");
    addRawKey(r2, "↓", KEY_DOWN, MOD_NONE, "key-char");
    addRawKey(r2, "→", KEY_RIGHT, MOD_NONE, "key-char");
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

    // Row 4: 返回 | 英文 | 123 | Space | ↵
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

    bool need_rebuild = false;
    if (shift_once_) {
        shift_once_ = false;
        need_rebuild = true;
    }
    if (ctrl_sticky_ || alt_sticky_) {
        ctrl_sticky_ = false;
        alt_sticky_ = false;
        need_rebuild = true;
    }
    if (need_rebuild) rebuildKeyArea();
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
    bridge_.sendAsciiChar(' ');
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
    bridge_.sendKey(KEY_ENTER, MOD_NONE);
}

void KeyboardUI::onBackspaceStep() {
    if (engine_.hasPreedit()) {
        engine_.backspace();
        cand_page_ = 0;
        if (!engine_.hasPreedit()) {
            // Stop repeat at the end of pinyin so it never bleeds into committed text
            stopBackspaceRepeat();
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
    bridge_.sendKey(KEY_BACKSPACE, MOD_NONE);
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

void KeyboardUI::startBackspaceRepeat() {
    stopBackspaceRepeat();
    bs_delay_timer_ = g_timeout_add(360, onBackspaceInitialTimer, this);
}

void KeyboardUI::stopBackspaceRepeat() {
    if (bs_delay_timer_) {
        g_source_remove(bs_delay_timer_);
        bs_delay_timer_ = 0;
    }
    if (bs_repeat_timer_) {
        g_source_remove(bs_repeat_timer_);
        bs_repeat_timer_ = 0;
    }
}

gboolean KeyboardUI::onBackspaceInitialTimer(gpointer data) {
    auto* self = static_cast<KeyboardUI*>(data);
    self->bs_delay_timer_ = 0;
    self->onBackspaceStep();
    self->bs_repeat_timer_ = g_timeout_add(85, onBackspaceRepeatTimer, self);
    return G_SOURCE_REMOVE;
}

gboolean KeyboardUI::onBackspaceRepeatTimer(gpointer data) {
    auto* self = static_cast<KeyboardUI*>(data);
    if (!self->bs_long_press_ || !gtk_gesture_is_active(self->bs_long_press_)) {
        self->bs_repeat_timer_ = 0;
        self->bs_long_pressed_ = false;
        return G_SOURCE_REMOVE;
    }
    self->onBackspaceStep();
    return G_SOURCE_CONTINUE;
}

} // namespace sogou_ime
