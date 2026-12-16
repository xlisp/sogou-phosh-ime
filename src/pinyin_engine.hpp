#pragma once

#include "scel_parser.hpp"

#include <pinyin.h>

#include <string>
#include <vector>

namespace sogou_ime {

struct Candidate {
    std::string text;
    bool from_scel = false;
    size_t scel_consumed = 0;      // bytes of remaining_raw_ consumed if from_scel
    guint libpinyin_index = 0;     // index in current libpinyin candidate list
};

class PinyinEngine {
public:
    PinyinEngine();
    ~PinyinEngine();

    PinyinEngine(const PinyinEngine&) = delete;
    PinyinEngine& operator=(const PinyinEngine&) = delete;

    bool init(const std::string& data_root = "");

    // Input editing
    void pushChar(char c);
    bool backspace(); // returns true if preedit was non-empty and modified
    void clear();

    // Select candidate by index; returns committed UTF-8 string if composition finished (else empty)
    std::string chooseCandidate(size_t index);

    // Commit raw ASCII pinyin (e.g. pressing Enter while composing)
    std::string commitRaw();

    // State queries
    bool hasPreedit() const { return !committed_prefix_.empty() || !remaining_raw_.empty(); }
    std::string displayPreedit() const;   // e.g. "你好 shi'jie"
    std::string rawPreedit() const { return committed_prefix_ + remaining_raw_; }
    const std::vector<Candidate>& candidates() const { return candidates_; }
    const std::vector<std::string>& predictions() const { return predictions_; }

    // Trigger follow-up word predictions after committing text
    void updatePredictions(const std::string& committed_text);
    void clearPredictions() { predictions_.clear(); }

    // Sogou .scel / text dictionary management
    bool importDictionary(const std::string& src_path, ScelMeta* meta = nullptr, std::string* err = nullptr);
    void reloadDictionaries();
    std::string scelDir() const { return scel_dir_; }
    size_t customEntryCount() const { return scel_store_.totalEntries(); }
    size_t customFileCount() const { return scel_store_.loadedFiles(); }

    void saveUserData();

private:
    void recomputeCandidates();
    static std::string findLibpinyinSystemDir();

    pinyin_context_t* ctx_ = nullptr;
    pinyin_instance_t* inst_ = nullptr;

    std::string data_root_;
    std::string libpinyin_user_dir_;
    std::string scel_dir_;
    std::string user_freq_path_;

    ScelDictStore scel_store_;

    std::string committed_prefix_; // Chinese prefix already chosen in current composition
    std::string remaining_raw_;    // remaining unchosen pinyin letters
    std::string segmented_pinyin_; // e.g. "shi'jie"
    size_t parsed_len_ = 0;

    std::vector<Candidate> candidates_;
    std::vector<std::string> predictions_;
    int commit_counter_ = 0;
};

} // namespace sogou_ime
