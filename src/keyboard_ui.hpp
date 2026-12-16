#pragma once

#include "pinyin_engine.hpp"
#include "wayland_bridge.hpp"

#include <gtk/gtk.h>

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
    void onPunctPressed(const std::string& punct);
    void onCandidateSelected(size_t global_index);
    void onPredictionSelected(const std::string& word);
    void onClearPreedit();
    void switchLayer(KeyboardLayer layer);
    void toggleCnEn();

    // Backspace long-press repeat helpers
    void startBackspaceRepeat();
    void stopBackspaceRepeat();
    static gboolean onBackspaceInitialTimer(gpointer data);
    static gboolean onBackspaceRepeatTimer(gpointer data);

    // Helper to create styled touch buttons
    GtkWidget* makeKeyButton(const std::string& label,
                             const std::string& css_class,
                             GCallback callback,
                             gpointer user_data = nullptr,
                             bool expand = true);
    GtkWidget* makeBackspaceButton();

    PinyinEngine& engine_;
    WaylandBridge& bridge_;

    GtkWidget* window_ = nullptr;
    GtkWidget* root_box_ = nullptr;
    GtkWidget* preedit_row_ = nullptr;
    GtkWidget* preedit_label_ = nullptr;
    GtkWidget* clear_preedit_btn_ = nullptr;
    GtkWidget* cand_bar_ = nullptr;
    GtkWidget* key_area_ = nullptr;

    KeyboardLayer layer_ = KeyboardLayer::CN;
    bool cn_mode_ = true;
    bool shift_once_ = false;
    bool caps_lock_ = false;
    bool ctrl_sticky_ = false;
    bool alt_sticky_ = false;
    bool expanded_cands_ = false;
    size_t cand_page_ = 0;

    bool visible_ = false;
    bool user_forced_hide_ = false;

    guint bs_delay_timer_ = 0;
    guint bs_repeat_timer_ = 0;
    GtkGesture* bs_long_press_ = nullptr;
    bool bs_long_pressed_ = false;
};

} // namespace sogou_ime
