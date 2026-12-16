#include "scel_parser.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace fs = std::filesystem;

namespace sogou_ime {

namespace {

uint16_t readU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

void appendUtf8Codepoint(std::string& out, uint32_t cp) {
    if (cp == 0) return;
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

std::string stripApostrophes(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char ch : s) {
        if (ch >= 'a' && ch <= 'z') out.push_back(static_cast<char>(ch));
        else if (ch >= 'A' && ch <= 'Z') out.push_back(static_cast<char>(std::tolower(ch)));
    }
    return out;
}

} // namespace

std::string ScelParser::utf16leToUtf8(const uint8_t* data, size_t byte_len) {
    std::string out;
    out.reserve(byte_len);
    for (size_t i = 0; i + 1 < byte_len; i += 2) {
        uint16_t u = readU16LE(data + i);
        if (u == 0) break;
        if (u >= 0xD800 && u <= 0xDBFF && i + 3 < byte_len) {
            uint16_t low = readU16LE(data + i + 2);
            if (low >= 0xDC00 && low <= 0xDFFF) {
                uint32_t cp = 0x10000 + (((static_cast<uint32_t>(u) - 0xD800) << 10) |
                                         (static_cast<uint32_t>(low) - 0xDC00));
                appendUtf8Codepoint(out, cp);
                i += 2;
                continue;
            }
        }
        appendUtf8Codepoint(out, u);
    }
    return out;
}

void ScelParser::normalizePinyin(const std::string& raw_pinyin,
                                 std::string& out_separated,
                                 std::string& out_flat,
                                 std::string& out_initials) {
    out_separated.clear();
    out_flat.clear();
    out_initials.clear();

    std::string cur;
    auto flushSyllable = [&]() {
        if (cur.empty()) return;
        if (!out_separated.empty()) out_separated.push_back('\'');
        out_separated += cur;
        out_flat += cur;
        out_initials.push_back(cur[0]);
        cur.clear();
    };

    for (unsigned char c : raw_pinyin) {
        if (std::isalpha(c)) {
            cur.push_back(static_cast<char>(std::tolower(c)));
        } else if (c == '\'' || c == ' ' || c == '-' || c == '_') {
            flushSyllable();
        }
    }
    flushSyllable();
}

bool ScelParser::parseScelFile(const std::string& path,
                               std::vector<DictEntry>& out_entries,
                               ScelMeta* out_meta,
                               std::string* out_error) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        if (out_error) *out_error = "Cannot open file: " + path;
        return false;
    }

    std::vector<uint8_t> buf((std::istreambuf_iterator<char>(ifs)),
                             std::istreambuf_iterator<char>());
    if (buf.size() < 0x2628) {
        if (out_error) *out_error = "File too small to be a valid .scel file";
        return false;
    }

    // Check Sogou .scel magic header (0x40 0x15 0x00 0x00)
    if (buf[0] != 0x40 || buf[1] != 0x15 || buf[2] != 0x00 || buf[3] != 0x00) {
        if (out_error) *out_error = "Invalid .scel magic header";
        return false;
    }

    if (out_meta) {
        out_meta->name = utf16leToUtf8(buf.data() + 0x0130, 0x0338 - 0x0130);
        out_meta->category = utf16leToUtf8(buf.data() + 0x0338, 0x0540 - 0x0338);
        out_meta->description = utf16leToUtf8(buf.data() + 0x0540, 0x0D40 - 0x0540);
        out_meta->examples = utf16leToUtf8(buf.data() + 0x0D40, 0x1540 - 0x0D40);
        out_meta->entry_count = 0;
    }

    // Parse Pinyin table at 0x1540 .. 0x2628
    std::unordered_map<uint16_t, std::string> py_table;
    size_t pos = 0x1540;
    // Skip 4-byte pinyin table magic (0x9D 0x01 0x00 0x00) if present
    if (pos + 4 <= buf.size() && buf[pos] == 0x9D && buf[pos + 1] == 0x01) {
        pos += 4;
    }

    const size_t chinese_start = 0x2628;
    while (pos + 4 <= chinese_start) {
        uint16_t idx = readU16LE(buf.data() + pos);
        uint16_t py_len = readU16LE(buf.data() + pos + 2);
        pos += 4;
        if (py_len == 0 || pos + py_len > chinese_start) break;
        std::string py = utf16leToUtf8(buf.data() + pos, py_len);
        pos += py_len;
        if (!py.empty()) {
            py_table[idx] = py;
        }
    }

    if (py_table.empty()) {
        if (out_error) *out_error = "Empty pinyin table in .scel file";
        return false;
    }

    // Parse Chinese phrases starting at 0x2628
    pos = chinese_start;
    size_t added = 0;
    while (pos + 4 <= buf.size()) {
        uint16_t same_count = readU16LE(buf.data() + pos);
        uint16_t py_idx_bytes = readU16LE(buf.data() + pos + 2);
        pos += 4;

        if (same_count == 0 || py_idx_bytes == 0 || (py_idx_bytes % 2) != 0) break;
        if (pos + py_idx_bytes > buf.size()) break;

        std::string raw_py;
        size_t num_syllables = py_idx_bytes / 2;
        bool valid_py = true;
        for (size_t s = 0; s < num_syllables; ++s) {
            uint16_t py_idx = readU16LE(buf.data() + pos + s * 2);
            auto it = py_table.find(py_idx);
            if (it == py_table.end()) {
                valid_py = false;
                break;
            }
            if (!raw_py.empty()) raw_py.push_back('\'');
            raw_py += it->second;
        }
        pos += py_idx_bytes;

        std::string sep, flat, initials;
        if (valid_py) {
            normalizePinyin(raw_py, sep, flat, initials);
        }

        for (uint16_t w = 0; w < same_count; ++w) {
            if (pos + 2 > buf.size()) break;
            uint16_t word_bytes = readU16LE(buf.data() + pos);
            pos += 2;
            if (pos + word_bytes > buf.size()) break;
            std::string word = utf16leToUtf8(buf.data() + pos, word_bytes);
            pos += word_bytes;

            if (pos + 2 > buf.size()) break;
            uint16_t ext_len = readU16LE(buf.data() + pos);
            pos += 2;
            if (pos + ext_len > buf.size()) break;

            uint32_t freq = 1;
            if (ext_len >= 2) {
                freq = readU16LE(buf.data() + pos);
                if (freq == 0) freq = 1;
            }
            pos += ext_len;

            if (valid_py && !word.empty() && !flat.empty()) {
                DictEntry entry;
                entry.word = std::move(word);
                entry.pinyin = sep;
                entry.flat_pinyin = flat;
                entry.initials = initials;
                entry.freq = freq;
                out_entries.push_back(std::move(entry));
                ++added;
            }
        }
    }

    if (out_meta) {
        out_meta->entry_count = added;
    }
    return added > 0;
}

bool ScelParser::parseTextFile(const std::string& path,
                               std::vector<DictEntry>& out_entries,
                               std::string* out_error) {
    std::ifstream ifs(path);
    if (!ifs) {
        if (out_error) *out_error = "Cannot open text dictionary: " + path;
        return false;
    }

    std::string line;
    size_t added = 0;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        // Split by tab or spaces
        std::vector<std::string> parts;
        std::string tok;
        bool has_tab = (line.find('\t') != std::string::npos);
        if (has_tab) {
            std::stringstream ss(line);
            while (std::getline(ss, tok, '\t')) {
                if (!tok.empty()) parts.push_back(tok);
            }
        } else {
            std::istringstream iss(line);
            while (iss >> tok) parts.push_back(tok);
        }

        if (parts.size() < 2) continue;

        // Detect which column is pinyin (ASCII letters / apostrophes) and which is Chinese word
        auto isPinyinCol = [](const std::string& s) {
            bool has_alpha = false;
            for (unsigned char c : s) {
                if (std::isalpha(c)) has_alpha = true;
                else if (c == '\'' || c == ' ' || c == '-') continue;
                else return false;
            }
            return has_alpha;
        };

        std::string raw_py, word;
        uint32_t freq = 10;
        if (isPinyinCol(parts[0])) {
            raw_py = parts[0];
            word = parts[1];
            if (parts.size() >= 3) {
                try { freq = static_cast<uint32_t>(std::stoul(parts[2])); } catch (...) {}
            }
        } else if (isPinyinCol(parts[1])) {
            word = parts[0];
            raw_py = parts[1];
            if (parts.size() >= 3) {
                try { freq = static_cast<uint32_t>(std::stoul(parts[2])); } catch (...) {}
            }
        } else {
            continue;
        }

        DictEntry entry;
        entry.word = word;
        normalizePinyin(raw_py, entry.pinyin, entry.flat_pinyin, entry.initials);
        entry.freq = std::max<uint32_t>(1, freq);
        if (!entry.word.empty() && !entry.flat_pinyin.empty()) {
            out_entries.push_back(std::move(entry));
            ++added;
        }
    }

    return added > 0;
}

void ScelDictStore::clear() {
    exact_map_.clear();
    initials_map_.clear();
    total_entries_ = 0;
    loaded_files_ = 0;
}

void ScelDictStore::addEntry(const DictEntry& entry) {
    auto& exact_vec = exact_map_[entry.flat_pinyin];
    bool updated = false;
    for (auto& existing : exact_vec) {
        if (existing.word == entry.word) {
            existing.freq = std::max(existing.freq, entry.freq);
            updated = true;
            break;
        }
    }
    if (!updated) {
        exact_vec.push_back(entry);
        ++total_entries_;
    }

    if (entry.initials.size() >= 2 && entry.initials != entry.flat_pinyin) {
        auto& init_vec = initials_map_[entry.initials];
        if (init_vec.size() < 200) {
            bool dup = false;
            for (const auto& e : init_vec) {
                if (e.word == entry.word) { dup = true; break; }
            }
            if (!dup) init_vec.push_back(entry);
        }
    }
}

bool ScelDictStore::loadFile(const std::string& path, ScelMeta* meta, std::string* err) {
    std::vector<DictEntry> entries;
    bool ok = false;
    std::string ext = fs::path(path).extension().string();
    for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    if (ext == ".scel") {
        ok = ScelParser::parseScelFile(path, entries, meta, err);
    } else {
        ok = ScelParser::parseTextFile(path, entries, err);
        if (meta && ok) {
            meta->name = fs::path(path).filename().string();
            meta->entry_count = entries.size();
        }
    }
    if (!ok) return false;

    for (const auto& e : entries) {
        addEntry(e);
    }
    ++loaded_files_;
    return true;
}

size_t ScelDictStore::loadDirectory(const std::string& dir_path) {
    if (!fs::exists(dir_path) || !fs::is_directory(dir_path)) return 0;
    size_t count = 0;
    for (const auto& entry : fs::directory_iterator(dir_path)) {
        if (!entry.is_regular_file()) continue;
        std::string ext = entry.path().extension().string();
        for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".scel" || ext == ".txt" || ext == ".dict") {
            if (loadFile(entry.path().string())) {
                ++count;
            }
        }
    }
    return count;
}

void ScelDictStore::loadUserFreq(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs) return;
    std::string line;
    while (std::getline(ifs, line)) {
        auto tab = line.find('\t');
        if (tab == std::string::npos) continue;
        std::string word = line.substr(0, tab);
        try {
            uint32_t cnt = static_cast<uint32_t>(std::stoul(line.substr(tab + 1)));
            if (!word.empty() && cnt > 0) user_freq_[word] = cnt;
        } catch (...) {}
    }
}

void ScelDictStore::saveUserFreq(const std::string& path) const {
    fs::path p(path);
    if (p.has_parent_path()) {
        std::error_code ec;
        fs::create_directories(p.parent_path(), ec);
    }
    std::ofstream ofs(path, std::ios::trunc);
    if (!ofs) return;
    for (const auto& [word, cnt] : user_freq_) {
        ofs << word << '\t' << cnt << '\n';
    }
}

void ScelDictStore::recordSelection(const std::string& word) {
    if (!word.empty()) {
        user_freq_[word] += 1;
    }
}

uint32_t ScelDictStore::getUserBoost(const std::string& word) const {
    auto it = user_freq_.find(word);
    return it == user_freq_.end() ? 0 : it->second;
}

std::vector<DictMatch> ScelDictStore::query(const std::string& raw_input, size_t max_results) const {
    std::vector<DictMatch> results;
    std::string clean = stripApostrophes(raw_input);
    if (clean.empty()) return results;

    std::unordered_set<std::string> seen;

    auto pushCandidate = [&](const DictEntry& e, size_t consumed, uint64_t base_bonus) {
        if (!seen.insert(e.word).second) return;
        uint64_t boost = static_cast<uint64_t>(getUserBoost(e.word)) * 50000ULL;
        DictMatch m;
        m.word = e.word;
        m.pinyin = e.pinyin;
        m.consumed_chars = consumed;
        m.score = base_bonus + static_cast<uint64_t>(e.freq) + boost;
        results.push_back(std::move(m));
    };

    // 1. Exact full pinyin match (highest priority)
    auto exact_it = exact_map_.find(clean);
    if (exact_it != exact_map_.end()) {
        for (const auto& e : exact_it->second) {
            pushCandidate(e, clean.size(), 10000000ULL);
        }
    }

    // 2. Exact jianpin (initials) match
    if (clean.size() >= 2) {
        auto init_it = initials_map_.find(clean);
        if (init_it != initials_map_.end()) {
            for (const auto& e : init_it->second) {
                pushCandidate(e, clean.size(), 5000000ULL);
            }
        }
    }

    // 3. Longest prefix matches in exact_map_ (for partial selection on long pinyin)
    if (clean.size() >= 2) {
        for (size_t len = clean.size() - 1; len >= 1; --len) {
            auto it = exact_map_.find(clean.substr(0, len));
            if (it != exact_map_.end()) {
                for (const auto& e : it->second) {
                    pushCandidate(e, len, 1000000ULL + len * 100000ULL);
                }
            }
            if (results.size() >= max_results * 2) break;
        }
    }

    std::sort(results.begin(), results.end(), [](const DictMatch& a, const DictMatch& b) {
        if (a.consumed_chars != b.consumed_chars) return a.consumed_chars > b.consumed_chars;
        return a.score > b.score;
    });

    if (results.size() > max_results) {
        results.resize(max_results);
    }
    return results;
}

} // namespace sogou_ime
