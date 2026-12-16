#include "pinyin_engine.hpp"
#include "scel_parser.hpp"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(cond) do { \
    if (!(cond)) { \
        std::cerr << "CHECK FAILED at line " << __LINE__ << ": " #cond "\n"; \
        return 1; \
    } \
} while (0)

namespace fs = std::filesystem;

static void writeU16(std::vector<uint8_t>& buf, size_t offset, uint16_t v) {
    if (buf.size() < offset + 2) buf.resize(offset + 2, 0);
    buf[offset] = static_cast<uint8_t>(v & 0xFF);
    buf[offset + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

static void pushU16(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

static void writeUtf16At(std::vector<uint8_t>& buf, size_t offset, const std::u16string& s) {
    for (size_t i = 0; i < s.size(); ++i) {
        writeU16(buf, offset + i * 2, static_cast<uint16_t>(s[i]));
    }
}

static void pushUtf16(std::vector<uint8_t>& buf, const std::u16string& s) {
    for (char16_t ch : s) {
        pushU16(buf, static_cast<uint16_t>(ch));
    }
}

// Create a synthetic valid Sogou .scel binary file to test binary parser end-to-end
static std::string createSampleScel(const fs::path& dir) {
    std::vector<uint8_t> buf(0x2628, 0);
    // Header magic
    buf[0] = 0x40; buf[1] = 0x15; buf[2] = 0x00; buf[3] = 0x00;
    buf[4] = 0x44; buf[5] = 0x43; buf[6] = 0x53; buf[7] = 0x01;
    buf[8] = 0x01;

    // Metadata
    writeUtf16At(buf, 0x0130, u"搜狗测试词库");
    writeUtf16At(buf, 0x0338, u"科技");

    // Pinyin table at 0x1540
    size_t pos = 0x1540;
    buf[pos++] = 0x9D; buf[pos++] = 0x01; buf[pos++] = 0x00; buf[pos++] = 0x00;

    std::vector<std::pair<uint16_t, std::u16string>> py_entries = {
        {0, u"sou"}, {1, u"gou"}, {2, u"wu"}, {3, u"ban"}, {4, u"tu"}, {5, u"shou"}, {6, u"ji"}
    };
    for (const auto& [idx, py] : py_entries) {
        writeU16(buf, pos, idx); pos += 2;
        writeU16(buf, pos, static_cast<uint16_t>(py.size() * 2)); pos += 2;
        writeUtf16At(buf, pos, py); pos += py.size() * 2;
    }

    // Phrase table at 0x2628
    // Group 1: "sou'gou" -> "搜狗输入法" (freq 5000)
    pushU16(buf, 1); // same_count
    pushU16(buf, 4); // 2 syllables * 2 bytes
    pushU16(buf, 0); // sou
    pushU16(buf, 1); // gou
    std::u16string w1 = u"搜狗输入法";
    pushU16(buf, static_cast<uint16_t>(w1.size() * 2));
    pushUtf16(buf, w1);
    pushU16(buf, 10); // ext_len
    pushU16(buf, 5000); // freq
    for (int i = 0; i < 8; ++i) buf.push_back(0);

    // Group 2: "wu'ban'tu'shou'ji" -> "乌班图手机" (freq 9000)
    pushU16(buf, 1);
    pushU16(buf, 10); // 5 syllables * 2 bytes
    pushU16(buf, 2); pushU16(buf, 3); pushU16(buf, 4); pushU16(buf, 5); pushU16(buf, 6);
    std::u16string w2 = u"乌班图手机";
    pushU16(buf, static_cast<uint16_t>(w2.size() * 2));
    pushUtf16(buf, w2);
    pushU16(buf, 10);
    pushU16(buf, 9000);
    for (int i = 0; i < 8; ++i) buf.push_back(0);

    fs::path p = dir / "test_sogou.scel";
    std::ofstream ofs(p, std::ios::binary);
    ofs.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    return p.string();
}

int main() {
    fs::path tmp = fs::temp_directory_path() / "sogou_phosh_ime_test";
    fs::remove_all(tmp);
    fs::create_directories(tmp);

    // 1. Test binary .scel parser
    std::string scel_path = createSampleScel(tmp);
    std::vector<sogou_ime::DictEntry> entries;
    sogou_ime::ScelMeta meta;
    std::string err;
    bool ok = sogou_ime::ScelParser::parseScelFile(scel_path, entries, &meta, &err);
    CHECK(ok);
    CHECK(meta.name == "搜狗测试词库");
    CHECK(meta.category == "科技");
    CHECK(entries.size() == 2);
    std::cout << "[PASS] ScelParser binary .scel: name=" << meta.name
              << ", entries=" << entries.size() << "\n";

    // 2. Test PinyinEngine + libpinyin + Sogou .scel import
    sogou_ime::PinyinEngine engine;
    CHECK(engine.init((tmp / "data").string()));
    CHECK(engine.importDictionary(scel_path, &meta, &err));

    // Test Sogou .scel custom phrase lookup
    for (char c : std::string("wubantushouji")) engine.pushChar(c);
    CHECK(!engine.candidates().empty());
    std::cout << "[PASS] Sogou .scel full match: wubantushouji -> "
              << engine.candidates()[0].text << "\n";
    CHECK(engine.candidates()[0].text == "乌班图手机");
    std::string committed = engine.chooseCandidate(0);
    CHECK(committed == "乌班图手机");

    // Test Sogou .scel jianpin lookup ("wbtsj")
    for (char c : std::string("wbtsj")) engine.pushChar(c);
    bool found_jianpin = false;
    for (const auto& c : engine.candidates()) {
        if (c.text == "乌班图手机") found_jianpin = true;
    }
    CHECK(found_jianpin);
    std::cout << "[PASS] Sogou .scel jianpin match: wbtsj -> 乌班图手机\n";
    engine.clear();

    // Test libpinyin full sentence ("nihaoshijie")
    for (char c : std::string("nihaoshijie")) engine.pushChar(c);
    CHECK(!engine.candidates().empty());
    std::cout << "[PASS] libpinyin sentence: nihaoshijie (" << engine.displayPreedit()
              << ") -> " << engine.candidates()[0].text << "\n";

    // Test partial candidate selection ("nihaoshijie" -> pick "你好" -> keep "shijie")
    size_t nihao_idx = engine.candidates().size();
    for (size_t i = 0; i < engine.candidates().size(); ++i) {
        if (engine.candidates()[i].text == "你好") {
            nihao_idx = i;
            break;
        }
    }
    if (nihao_idx < engine.candidates().size()) {
        std::string partial = engine.chooseCandidate(nihao_idx);
        CHECK(partial.empty());
        std::cout << "[PASS] Partial select: preedit now = " << engine.displayPreedit()
                  << ", next top cand = " << (engine.candidates().empty() ? "" : engine.candidates()[0].text)
                  << "\n";
        std::string full = engine.chooseCandidate(0);
        CHECK(!full.empty());
        std::cout << "[PASS] Completed multi-step commit = " << full << "\n";
    }

    // Test follow-up predictions
    CHECK(!engine.predictions().empty());
    std::cout << "[PASS] Follow-up predictions count = " << engine.predictions().size()
              << " (first: " << engine.predictions()[0] << ")\n";

    // Regression test: selecting 2nd, 3rd, 4th, 5th... candidates must NEVER trigger libpinyin assert!
    const char* regression_inputs[] = {"tuichu", "shi", "zhongguo", "xuyao", "shurufa"};
    for (const char* py : regression_inputs) {
        for (size_t target_idx = 0; target_idx < 10; ++target_idx) {
            engine.clear();
            for (const char* p = py; *p; ++p) engine.pushChar(*p);
            if (target_idx >= engine.candidates().size()) break;
            std::string res = engine.chooseCandidate(target_idx);
            // If partial, finish remaining
            int guard = 0;
            while (res.empty() && engine.hasPreedit() && !engine.candidates().empty() && guard++ < 10) {
                res = engine.chooseCandidate(0);
            }
            CHECK(!res.empty());
        }
    }
    std::cout << "[PASS] Multi-candidate index (0..9) selection regression test passed!\n";

    fs::remove_all(tmp);
    std::cout << "ALL TESTS PASSED!\n";
    return 0;
}
