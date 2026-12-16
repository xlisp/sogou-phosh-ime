#include "keyboard_ui.hpp"
#include "pinyin_engine.hpp"
#include "wayland_bridge.hpp"

#include <glib-unix.h>
#include <gtk/gtk.h>

#include <csignal>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

namespace {

void printUsage(const char* prog) {
    std::cout
        << "用法: " << prog << " [选项]\n"
        << "  (无参数)             启动 Phosh 原生中文拼音触屏键盘 (Wayland + DBus sm.puri.OSK0)\n"
        << "  --import <文件>      导入搜狗 .scel 细胞词库或 .txt 文本词库并热重载\n"
        << "  --test <拼音>        在命令行测试拼音引擎与搜狗词库候选词\n"
        << "  --info               显示词库目录与已加载词条数量\n"
        << "  --show               启动后立即显示键盘窗口\n"
        << "  --help               显示此帮助信息\n";
}

void notifyRunningDaemonReload() {
    // Send SIGUSR1 to any running sogou-phosh-ime instance so it hot-reloads .scel dicts
    int ret = std::system("pkill -USR1 -x sogou-phosh-ime >/dev/null 2>&1");
    (void)ret;
}

} // namespace

int main(int argc, char* argv[]) {
    bool start_visible = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            printUsage(argv[0]);
            return 0;
        }
        if (std::strcmp(argv[i], "--import") == 0) {
            if (i + 1 >= argc) {
                std::cerr << "错误: --import 需要指定 .scel 或 .txt 文件路径\n";
                return 1;
            }
            sogou_ime::PinyinEngine engine;
            if (!engine.init()) return 1;

            sogou_ime::ScelMeta meta;
            std::string err;
            if (!engine.importDictionary(argv[i + 1], &meta, &err)) {
                std::cerr << "导入失败: " << err << "\n";
                return 1;
            }
            std::cout << "导入成功!\n";
            if (!meta.name.empty()) std::cout << "  词库名称: " << meta.name << "\n";
            if (!meta.category.empty()) std::cout << "  词库分类: " << meta.category << "\n";
            std::cout << "  导入词条: " << meta.entry_count << "\n";
            std::cout << "  词库目录: " << engine.scelDir() << "\n";
            notifyRunningDaemonReload();
            return 0;
        }
        if (std::strcmp(argv[i], "--test") == 0) {
            if (i + 1 >= argc) {
                std::cerr << "错误: --test 需要指定拼音字符串，例如 --test nihaoshijie\n";
                return 1;
            }
            sogou_ime::PinyinEngine engine;
            if (!engine.init()) return 1;

            std::string py = argv[i + 1];
            for (char c : py) engine.pushChar(c);

            std::cout << "输入拼音: " << py << "\n";
            std::cout << "分词结果: " << engine.displayPreedit() << "\n";
            std::cout << "已加载自定义/搜狗词库文件数: " << engine.customFileCount()
                      << " (词条数: " << engine.customEntryCount() << ")\n";
            std::cout << "候选词 (前 15 个):\n";
            const auto& cands = engine.candidates();
            for (size_t idx = 0; idx < cands.size() && idx < 15; ++idx) {
                std::cout << "  " << (idx + 1) << ". " << cands[idx].text
                          << (cands[idx].from_scel ? " [搜狗/自定义词库]" : "") << "\n";
            }
            return 0;
        }
        if (std::strcmp(argv[i], "--info") == 0) {
            sogou_ime::PinyinEngine engine;
            if (!engine.init()) return 1;
            std::cout << "搜狗/自定义词库目录: " << engine.scelDir() << "\n";
            std::cout << "已加载词库文件数: " << engine.customFileCount() << "\n";
            std::cout << "已加载自定义词条数: " << engine.customEntryCount() << "\n";
            return 0;
        }
        if (std::strcmp(argv[i], "--show") == 0) {
            start_visible = true;
        }
    }

    // Ensure Wayland backend for GTK3
    g_setenv("GDK_BACKEND", "wayland", TRUE);
    gtk_init(&argc, &argv);

    sogou_ime::PinyinEngine engine;
    if (!engine.init()) {
        std::cerr << "[sogou-phosh-ime] PinyinEngine initialization failed\n";
        return 1;
    }

    sogou_ime::WaylandBridge bridge;
    sogou_ime::KeyboardUI ui(engine, bridge);

    if (!ui.init()) {
        std::cerr << "[sogou-phosh-ime] KeyboardUI initialization failed\n";
        return 1;
    }

    if (!bridge.init(
            [&ui](bool active) { ui.onImActiveChanged(active); },
            [&ui](bool visible) { ui.onDbusSetVisible(visible); })) {
        std::cerr << "[sogou-phosh-ime] WaylandBridge initialization failed\n";
        return 1;
    }

    // SIGUSR1 hot-reloads .scel dictionaries
    g_unix_signal_add(SIGUSR1, [](gpointer data) -> gboolean {
        auto* eng = static_cast<sogou_ime::PinyinEngine*>(data);
        eng->reloadDictionaries();
        std::cout << "[sogou-phosh-ime] Reloaded dictionaries: "
                  << eng->customFileCount() << " files, "
                  << eng->customEntryCount() << " entries\n";
        return G_SOURCE_CONTINUE;
    }, &engine);

    // Clean exit on SIGTERM / SIGINT (saves user learning data)
    g_unix_signal_add(SIGTERM, [](gpointer) -> gboolean {
        gtk_main_quit();
        return G_SOURCE_REMOVE;
    }, nullptr);
    g_unix_signal_add(SIGINT, [](gpointer) -> gboolean {
        gtk_main_quit();
        return G_SOURCE_REMOVE;
    }, nullptr);

    if (start_visible) {
        ui.showKeyboard();
    }

    std::cout << "[sogou-phosh-ime] Running on Phosh Wayland (scel dir: "
              << engine.scelDir() << ", custom entries: "
              << engine.customEntryCount() << ")\n";

    gtk_main();
    engine.saveUserData();
    return 0;
}
