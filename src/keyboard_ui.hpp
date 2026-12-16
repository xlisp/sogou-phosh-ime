#pragma once

#include "pinyin_engine.hpp"
#include "wayland_bridge.hpp"

#include <gtk/gtk.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sogou_ime {

enum class KeyboardLayer {
    CN,
    EN,
    SYM_CN,
    SYM_EN,
    TERM,
};

class KeyboardUI {
public:
    KeyboardUI(PinyinEngine& engine, WaylandBridge& bridge);
    ~KeyboardUI();

    bool init();
    void showKeyboard();
    void hideKeyboard();
    bool isVisible() const { return visible_; }

    void onImActiveChanged(bool active);
    void onDbusSetVisible(bool visible);

private:
    void applyCss();
    void buildUi();
    void rebuildTopBar();
    void rebuildKeyArea();
    void buildCnLayer();
    void buildEnLayer();
    void buildSymLayer(bool cn_punct);
    void buildTermLayer();
    void buildExpandedCandidates();

    // Key action handlers
    void onPinyinLetter(char c);
    void onEnglishLetter(char c);
    void onSpacePressed();
    void onEnterPressed();
    void onBackspaceStep();
    void onArrowKey(uint32_t evdev_keycode);
    void onRawControlKey(uint32_t evdev_keycode, uint32_t fixed_mods = MOD_NONE);
    void onPunctPressed(const std::string& punct);
    void onCandidateSelected(size_t global_index);
    void onPredictionSelected(const std::string& word);
    void onClearPreedit();
    void switchLayer(KeyboardLayer layer);
    void toggleCnEn();
    void toggleHaptic();

    // Haptic feedback helpers
    bool isTwrpMode() const;
    void updateThemeClass();
    void vibrateKey(HapticKind kind = HapticKind::KeyPress);
    void attachHaptic(GtkWidget* btn);

    // Long-press repeat helpers (Backspace & Arrow keys)
    void stopKeyRepeat();
    static gboolean onKeyRepeatTimer(gpointer data);

    // Helper to create styled touch buttons
    GtkWidget* makeKeyButton(const std::string& label,
                             const std::string& css_class,
                             GCallback callback,
                             gpointer user_data = nullptr,
                             bool expand = true);
    GtkWidget* makeTwrpDualKey(char primary_ch,
                               char secondary_ch,
                               bool expand = true);
    GtkWidget* makeRepeatKeyButton(const std::string& label,
                                   const std::string& css_class,
                                   std::function<void()> on_step,
                                   bool expand = true);
    GtkWidget* makeBackspaceButton(const std::string& css_class = "key-fn");
    GtkWidget* makeArrowButton(const std::string& label,
                               uint32_t evdev_keycode,
                               bool expand = true);

    PinyinEngine& engine_;
    WaylandBridge& bridge_;

    GtkWidget* window_ = nullptr;
    GtkWidget* root_box_ = nullptr;
    GtkWidget* preedit_row_ = nullptr;
    GtkWidget* preedit_label_ = nullptr;
    GtkWidget* clear_preedit_btn_ = nullptr;
    GtkWidget* haptic_btn_ = nullptr;
    GtkWidget* cand_bar_ = nullptr;
    GtkWidget* key_area_ = nullptr;

    KeyboardLayer layer_ = KeyboardLayer::CN;
    bool cn_mode_ = true;
    bool haptic_enabled_ = true;
    bool shift_once_ = false;
    bool caps_lock_ = false;
    bool ctrl_sticky_ = false;
    bool alt_sticky_ = false;
    bool expanded_cands_ = false;
    size_t cand_page_ = 0;

    bool visible_ = false;
    bool user_forced_hide_ = false;

    guint repeat_timer_ = 0;
    GtkGesture* repeat_gesture_ = nullptr;
    GtkWidget* repeat_btn_ = nullptr;
    std::function<void()> repeat_action_;
};

} // namespace sogou_ime
