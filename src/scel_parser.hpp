#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace sogou_ime {

struct DictEntry {
    std::string word;        // UTF-8 Chinese phrase
    std::string pinyin;      // syllable-separated pinyin, e.g. "ni'hao"
    std::string flat_pinyin; // concatenated pinyin, e.g. "nihao"
    std::string initials;    // jianpin initials, e.g. "nh"
    uint32_t freq = 1;
};

struct ScelMeta {
    std::string name;
    std::string category;
    std::string description;
    std::string examples;
    size_t entry_count = 0;
};

class ScelParser {
public:
    // Parse a Sogou .scel binary cell dictionary file.
    static bool parseScelFile(const std::string& path,
                              std::vector<DictEntry>& out_entries,
                              ScelMeta* out_meta = nullptr,
                              std::string* out_error = nullptr);

    // Parse a plain-text dictionary (.txt / .dict) supporting Sogou export format:
    //   'ni'hao 你好
    //   ni'hao\t你好\t100
    //   nihao 你好
    static bool parseTextFile(const std::string& path,
                              std::vector<DictEntry>& out_entries,
                              std::string* out_error = nullptr);

    // Convert UTF-16LE buffer to UTF-8 string (stops at NUL or end).
    static std::string utf16leToUtf8(const uint8_t* data, size_t byte_len);

    // Normalize pinyin string: keep [a-z'], produce flat_pinyin and initials.
    static void normalizePinyin(const std::string& raw_pinyin,
                                std::string& out_separated,
                                std::string& out_flat,
                                std::string& out_initials);
};

struct DictMatch {
    std::string word;
    std::string pinyin;
    size_t consumed_chars = 0; // number of chars consumed from raw input
    uint64_t score = 0;
};

class ScelDictStore {
public:
    void clear();
    size_t loadDirectory(const std::string& dir_path);
    bool loadFile(const std::string& path, ScelMeta* meta = nullptr, std::string* err = nullptr);

    // Load / save user frequency boosts (word -> count)
    void loadUserFreq(const std::string& path);
    void saveUserFreq(const std::string& path) const;
    void recordSelection(const std::string& word);
    uint32_t getUserBoost(const std::string& word) const;

    // Query matching entries for raw input (without apostrophes, lowercase a-z)
    // Returns exact full matches, prefix matches, and jianpin (initial) matches sorted by score.
    std::vector<DictMatch> query(const std::string& raw_input, size_t max_results = 40) const;

    size_t totalEntries() const { return total_entries_; }
    size_t loadedFiles() const { return loaded_files_; }

private:
    void addEntry(const DictEntry& entry);

    // flat_pinyin -> entries
    std::unordered_map<std::string, std::vector<DictEntry>> exact_map_;
    // initials (jianpin) -> entries
    std::unordered_map<std::string, std::vector<DictEntry>> initials_map_;
    // user frequency boosts: word -> selection count
    std::unordered_map<std::string, uint32_t> user_freq_;

    size_t total_entries_ = 0;
    size_t loaded_files_ = 0;
};

} // namespace sogou_ime
