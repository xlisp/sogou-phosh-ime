#include "pinyin_engine.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <unordered_set>

namespace fs = std::filesystem;

namespace sogou_ime {

PinyinEngine::PinyinEngine() = default;

PinyinEngine::~PinyinEngine() {
    saveUserData();
    if (inst_) {
        pinyin_free_instance(inst_);
        inst_ = nullptr;
    }
    if (ctx_) {
        pinyin_fini(ctx_);
        ctx_ = nullptr;
    }
}

std::string PinyinEngine::findLibpinyinSystemDir() {
    const char* candidates[] = {
        "/usr/lib/aarch64-linux-gnu/libpinyin/data",
        "/usr/lib/x86_64-linux-gnu/libpinyin/data",
        "/usr/lib/libpinyin/data",
        "/usr/share/libpinyin/data",
    };
    for (const char* dir : candidates) {
        if (fs::exists(fs::path(dir) / "table.conf")) {
            return dir;
        }
    }
    return "/usr/lib/aarch64-linux-gnu/libpinyin/data";
}

bool PinyinEngine::init(const std::string& data_root) {
    if (data_root.empty()) {
        const char* home = std::getenv("HOME");
        std::string base = home ? std::string(home) : "/tmp";
        data_root_ = base + "/.local/share/sogou-phosh-ime";
    } else {
        data_root_ = data_root;
    }

    libpinyin_user_dir_ = data_root_ + "/libpinyin";
    scel_dir_ = data_root_ + "/scel";
    user_freq_path_ = data_root_ + "/user_freq.tsv";

    std::error_code ec;
    fs::create_directories(libpinyin_user_dir_, ec);
    fs::create_directories(scel_dir_, ec);

    std::string sys_dir = findLibpinyinSystemDir();
    ctx_ = pinyin_init(sys_dir.c_str(), libpinyin_user_dir_.c_str());
    if (!ctx_) {
        std::cerr << "[PinyinEngine] Failed to initialize libpinyin with sys_dir="
                  << sys_dir << " user_dir=" << libpinyin_user_dir_ << "\n";
        return false;
    }

    // Load all addon dictionaries from table.conf (4..15: art..technology)
    for (guint8 idx = 4; idx <= 15; ++idx) {
        pinyin_load_addon_phrase_library(ctx_, idx);
    }

    pinyin_option_t options =
        static_cast<pinyin_option_t>(
            IS_PINYIN |
            PINYIN_INCOMPLETE |
            USE_DIVIDED_TABLE |
            USE_RESPLIT_TABLE |
            DYNAMIC_ADJUST |
            PINYIN_CORRECT_ALL);
    pinyin_set_options(ctx_, options);
    pinyin_set_full_pinyin_scheme(ctx_, FULL_PINYIN_HANYU);

    inst_ = pinyin_alloc_instance(ctx_);
    if (!inst_) {
        std::cerr << "[PinyinEngine] Failed to allocate libpinyin instance\n";
        return false;
    }

    scel_store_.loadUserFreq(user_freq_path_);
    reloadDictionaries();

    return true;
}

void PinyinEngine::reloadDictionaries() {
    scel_store_.clear();
    scel_store_.loadDirectory(scel_dir_);
}

bool PinyinEngine::importDictionary(const std::string& src_path, ScelMeta* meta, std::string* err) {
    fs::path src(src_path);
    if (!fs::exists(src)) {
        if (err) *err = "File does not exist: " + src_path;
        return false;
    }

    // Validate first by loading into a temporary store or directly
    ScelMeta local_meta;
    if (!scel_store_.loadFile(src_path, &local_meta, err)) {
        return false;
    }

    // Copy into scel_dir_ so it persists across restarts
    fs::path dst = fs::path(scel_dir_) / src.filename();
    std::error_code ec;
    if (fs::weakly_canonical(src, ec) != fs::weakly_canonical(dst, ec)) {
        fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            if (err) *err = "Loaded, but failed to copy to " + dst.string() + ": " + ec.message();
            return false;
        }
    }

    if (meta) *meta = local_meta;
    return true;
}

void PinyinEngine::saveUserData() {
    if (ctx_) {
        pinyin_save(ctx_);
    }
    if (!user_freq_path_.empty()) {
        scel_store_.saveUserFreq(user_freq_path_);
    }
}

void PinyinEngine::pushChar(char c) {
    unsigned char uc = static_cast<unsigned char>(c);
    if (std::isalpha(uc)) {
        remaining_raw_.push_back(static_cast<char>(std::tolower(uc)));
    } else if (c == '\'' && !remaining_raw_.empty() && remaining_raw_.back() != '\'') {
        remaining_raw_.push_back('\'');
    } else {
        return;
    }
    predictions_.clear();
    recomputeCandidates();
}

bool PinyinEngine::backspace() {
    if (!remaining_raw_.empty()) {
        remaining_raw_.pop_back();
        if (remaining_raw_.empty() && committed_prefix_.empty()) {
            clear();
        } else {
            recomputeCandidates();
        }
        return true;
    }
    if (!committed_prefix_.empty()) {
        // Remove last UTF-8 codepoint from committed_prefix_
        while (!committed_prefix_.empty()) {
            unsigned char b = static_cast<unsigned char>(committed_prefix_.back());
            committed_prefix_.pop_back();
            if ((b & 0xC0) != 0x80) break;
        }
        recomputeCandidates();
        return true;
    }
    return false;
}

void PinyinEngine::clear() {
    committed_prefix_.clear();
    remaining_raw_.clear();
    segmented_pinyin_.clear();
    parsed_len_ = 0;
    candidates_.clear();
    if (inst_) {
        pinyin_reset(inst_);
    }
}

std::string PinyinEngine::displayPreedit() const {
    std::string out = committed_prefix_;
    if (!segmented_pinyin_.empty()) {
        if (!out.empty()) out.push_back(' ');
        out += segmented_pinyin_;
    } else if (!remaining_raw_.empty()) {
        if (!out.empty()) out.push_back(' ');
        out += remaining_raw_;
    }
    return out;
}

void PinyinEngine::recomputeCandidates() {
    candidates_.clear();
    segmented_pinyin_.clear();
    parsed_len_ = 0;

    if (!inst_ || remaining_raw_.empty()) {
        return;
    }

    pinyin_reset(inst_);
    parsed_len_ = pinyin_parse_more_full_pinyins(inst_, remaining_raw_.c_str());

    // Build segmented pinyin display string (e.g. "ni'hao'shi'jie")
    if (parsed_len_ > 0) {
        size_t pos = 0;
        while (pos < parsed_len_) {
            ChewingKeyRest* rest = nullptr;
            guint16 begin = 0, end = 0;
            if (pinyin_get_pinyin_key_rest(inst_, pos, &rest) && rest != nullptr &&
                pinyin_get_pinyin_key_rest_positions(inst_, rest, &begin, &end) &&
                begin < end && end <= remaining_raw_.size()) {
                if (!segmented_pinyin_.empty()) segmented_pinyin_.push_back('\'');
                segmented_pinyin_.append(remaining_raw_, begin, end - begin);
                pos = end;
            } else {
                ++pos;
            }
            while (pos < parsed_len_ && remaining_raw_[pos] == '\'') ++pos;
        }
        if (parsed_len_ < remaining_raw_.size()) {
            if (!segmented_pinyin_.empty()) segmented_pinyin_.push_back('\'');
            segmented_pinyin_.append(remaining_raw_, parsed_len_, remaining_raw_.size() - parsed_len_);
        }
    } else {
        segmented_pinyin_ = remaining_raw_;
    }

    std::unordered_set<std::string> seen;

    // 1. Query Sogou .scel / custom dictionaries first
    auto scel_matches = scel_store_.query(remaining_raw_, 30);

    // 2. Query libpinyin candidates
    std::vector<Candidate> lp_cands;
    if (parsed_len_ > 0) {
        pinyin_guess_sentence(inst_);
        pinyin_guess_candidates(inst_, 0, SORT_BY_PHRASE_LENGTH_AND_FREQUENCY);

        guint n_cand = 0;
        if (pinyin_get_n_candidate(inst_, &n_cand)) {
            guint limit = std::min<guint>(n_cand, 60);
            lp_cands.reserve(limit);
            for (guint i = 0; i < limit; ++i) {
                lookup_candidate_t* cand = nullptr;
                if (!pinyin_get_candidate(inst_, i, &cand) || !cand) continue;
                const gchar* str = nullptr;
                if (!pinyin_get_candidate_string(inst_, cand, &str) || !str || !*str) continue;

                Candidate c;
                c.text = str;
                c.from_scel = false;
                c.libpinyin_index = i;
                lp_cands.push_back(std::move(c));
            }
        }
    }

    // Merge strategy:
    // - Exact full-length Sogou .scel matches go first (boosted by user freq)
    // - Then top libpinyin sentence/phrase candidates
    // - Then partial Sogou .scel matches
    // - Then remaining libpinyin candidates
    auto pushUnique = [&](Candidate&& c) {
        if (seen.insert(c.text).second) {
            candidates_.push_back(std::move(c));
        }
    };

    size_t clean_len = 0;
    for (char ch : remaining_raw_) {
        if (ch != '\'') ++clean_len;
    }

    // Full-match Sogou .scel entries (exact match to full remaining_raw_)
    for (const auto& m : scel_matches) {
        if (m.consumed_chars == clean_len) {
            Candidate c;
            c.text = m.word;
            c.from_scel = true;
            c.scel_consumed = m.consumed_chars;
            pushUnique(std::move(c));
        }
    }

    // Top 8 libpinyin candidates (full sentence + top phrases)
    size_t lp_head = std::min<size_t>(lp_cands.size(), 8);
    for (size_t i = 0; i < lp_head; ++i) {
        pushUnique(std::move(lp_cands[i]));
    }

    // Partial Sogou .scel entries
    for (const auto& m : scel_matches) {
        if (m.consumed_chars < clean_len) {
            Candidate c;
            c.text = m.word;
            c.from_scel = true;
            c.scel_consumed = m.consumed_chars;
            pushUnique(std::move(c));
        }
    }

    // Remaining libpinyin candidates
    for (size_t i = lp_head; i < lp_cands.size(); ++i) {
        pushUnique(std::move(lp_cands[i]));
    }
}

std::string PinyinEngine::chooseCandidate(size_t index) {
    if (index >= candidates_.size()) return "";

    const Candidate chosen = candidates_[index];
    scel_store_.recordSelection(chosen.text);

    if (chosen.from_scel) {
        committed_prefix_ += chosen.text;
        // Consume matching non-apostrophe characters from remaining_raw_
        size_t consumed_alpha = 0;
        size_t pos = 0;
        while (pos < remaining_raw_.size() && consumed_alpha < chosen.scel_consumed) {
            if (remaining_raw_[pos] != '\'') ++consumed_alpha;
            ++pos;
        }
        while (pos < remaining_raw_.size() && remaining_raw_[pos] == '\'') ++pos;
        remaining_raw_.erase(0, pos);
    } else if (inst_) {
        lookup_candidate_t* cand = nullptr;
        if (pinyin_get_candidate(inst_, chosen.libpinyin_index, &cand) && cand) {
            lookup_candidate_type_t cand_type = NORMAL_CANDIDATE;
            pinyin_get_candidate_type(inst_, cand, &cand_type);
            guint8 nbest_idx = 0;
            if (cand_type == NBEST_MATCH_CANDIDATE) {
                pinyin_get_candidate_nbest_index(inst_, cand, &nbest_idx);
            }

            int next_key_offset = pinyin_choose_candidate(inst_, 0, cand);
            committed_prefix_ += chosen.text;

            // Determine byte position in remaining_raw_ corresponding to next_key_offset
            ChewingKeyRest* next_rest = nullptr;
            guint16 begin = 0, end = 0;
            if (next_key_offset >= 0 &&
                pinyin_get_pinyin_key_rest(inst_, static_cast<size_t>(next_key_offset), &next_rest) &&
                next_rest != nullptr &&
                pinyin_get_pinyin_key_rest_positions(inst_, next_rest, &begin, &end) &&
                begin < remaining_raw_.size()) {
                remaining_raw_.erase(0, begin);
                while (!remaining_raw_.empty() && remaining_raw_.front() == '\'') {
                    remaining_raw_.erase(0, 1);
                }
            } else if (parsed_len_ < remaining_raw_.size()) {
                remaining_raw_.erase(0, parsed_len_);
                while (!remaining_raw_.empty() && remaining_raw_.front() == '\'') {
                    remaining_raw_.erase(0, 1);
                }
            } else {
                // Full pinyin consumed: must re-guess sentence after adding constraint
                // before calling pinyin_train, otherwise libpinyin asserts token == constraint->m_token!
                if (cand_type == NBEST_MATCH_CANDIDATE) {
                    pinyin_train(inst_, nbest_idx);
                } else {
                    if (pinyin_guess_sentence(inst_)) {
                        pinyin_train(inst_, 0);
                    }
                }
                remaining_raw_.clear();
            }
        }
    }

    if (remaining_raw_.empty()) {
        std::string result = committed_prefix_;
        clear();
        updatePredictions(result);
        ++commit_counter_;
        if (commit_counter_ % 10 == 0) {
            saveUserData();
        }
        return result;
    }

    recomputeCandidates();
    return "";
}

std::string PinyinEngine::commitRaw() {
    std::string result = committed_prefix_ + remaining_raw_;
    clear();
    return result;
}

void PinyinEngine::updatePredictions(const std::string& committed_text) {
    predictions_.clear();
    if (!inst_ || committed_text.empty()) return;

    // Collect UTF-8 codepoint start byte offsets so we can fall back to last 2 or 1 chars
    std::vector<size_t> char_starts;
    for (size_t i = 0; i < committed_text.size(); ++i) {
        if ((static_cast<unsigned char>(committed_text[i]) & 0xC0) != 0x80) {
            char_starts.push_back(i);
        }
    }

    std::vector<std::string> prefixes;
    prefixes.push_back(committed_text);
    if (char_starts.size() > 2) {
        prefixes.push_back(committed_text.substr(char_starts[char_starts.size() - 2]));
    }
    if (char_starts.size() > 1) {
        prefixes.push_back(committed_text.substr(char_starts.back()));
    }

    std::unordered_set<std::string> seen;
    for (const auto& prefix : prefixes) {
        pinyin_reset(inst_);
        if (!pinyin_guess_predicted_candidates(inst_, prefix.c_str())) continue;

        guint n_cand = 0;
        if (!pinyin_get_n_candidate(inst_, &n_cand) || n_cand == 0) continue;

        guint limit = std::min<guint>(n_cand, 20);
        for (guint i = 0; i < limit; ++i) {
            lookup_candidate_t* cand = nullptr;
            if (!pinyin_get_candidate(inst_, i, &cand) || !cand) continue;
            const gchar* str = nullptr;
            if (!pinyin_get_candidate_string(inst_, cand, &str) || !str || !*str) continue;
            if (seen.insert(str).second) {
                predictions_.emplace_back(str);
            }
        }
        if (!predictions_.empty()) break;
    }
}

} // namespace sogou_ime
