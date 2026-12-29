#include <vector>
#include <string>
#include <algorithm>
#include <unordered_set>
#include <unordered_map>

class ComprehensiveMusicMatcher {
private:
    // 快速获取字符串中的字符（优化版）
    inline std::vector<std::string> getCharsFast(const std::string& str) const {
        std::vector<std::string> chars;
        chars.reserve(str.length() / 2);
        
        for (size_t i = 0; i < str.length(); ) {
            unsigned char c = static_cast<unsigned char>(str[i]);
            
            if ((c & 0x80) == 0) {
                // ASCII字符 (1字节)
                chars.emplace_back(1, str[i]);
                i += 1;
            } else if ((c & 0xE0) == 0xC0) {
                // 2字节UTF-8字符
                if (i + 1 < str.length()) {
                    chars.emplace_back(str.substr(i, 2));
                    i += 2;
                } else {
                    chars.emplace_back(1, str[i]);
                    i += 1;
                }
            } else if ((c & 0xF0) == 0xE0) {
                // 3字节UTF-8字符 (常见中文)
                if (i + 2 < str.length()) {
                    chars.emplace_back(str.substr(i, 3));
                    i += 3;
                } else {
                    chars.emplace_back(1, str[i]);
                    i += 1;
                }
            } else if ((c & 0xF8) == 0xF0) {
                // 4字节UTF-8字符
                if (i + 3 < str.length()) {
                    chars.emplace_back(str.substr(i, 4));
                    i += 4;
                } else {
                    chars.emplace_back(1, str[i]);
                    i += 1;
                }
            } else {
                chars.emplace_back(1, str[i]);
                i += 1;
            }
        }
        
        return chars;
    }
    
    // 检查字符是否为常见分隔符
    inline bool isCommonSeparator(char c) const {
        static const std::unordered_set<char> separators = {
            '-', '_', '|', '/', '\\', ':', ';', ',', '.', '~', '!', '@', '#', '$', '%', '^', '&', '*', '+', '='
        };
        return separators.find(c) != separators.end();
    }
    
    // 处理所有可能的括号、书名号和其他符号
    inline std::vector<std::string> processAllSymbols(const std::string& content) const {
        std::vector<std::string> extracted_parts;
        std::string remaining_content = content;
        
        // 定义所有需要处理的符号对
        struct SymbolPair {
            std::string left;
            std::string right;
        };
        
        std::vector<SymbolPair> symbol_pairs = {
            // 中文符号
            {"《", "》"},  // 中文书名号
            {"（", "）"},  // 中文圆括号
            {"【", "】"},  // 中文中括号
            {"｛", "｝"},  // 中文花括号
            // 英文符号
            {"(", ")"},    // 英文圆括号
            {"[", "]"},    // 英文中括号
            {"{", "}"},    // 英文花括号
            // 其他常见符号
            {"\"", "\""},  // 双引号
            {"'", "'"},    // 单引号
            {"\"", "\""},  // 中文双引号
            {"'", "'"}     // 中文单引号
        };
        
        // 循环处理所有符号
        bool found_symbol = true;
        while (found_symbol && !remaining_content.empty()) {
            found_symbol = false;
            std::string new_content = remaining_content;
            
            for (const auto& symbol_pair : symbol_pairs) {
                if (found_symbol) break;
                
                size_t left_pos = remaining_content.find(symbol_pair.left);
                if (left_pos != std::string::npos) {
                    size_t right_pos = remaining_content.find(symbol_pair.right, left_pos + symbol_pair.left.length());
                    if (right_pos != std::string::npos) {
                        std::string extracted = remaining_content.substr(
                            left_pos + symbol_pair.left.length(), 
                            right_pos - left_pos - symbol_pair.left.length()
                        );
                        if (!extracted.empty()) {
                            extracted_parts.push_back(extracted);
                        }
                        new_content = remaining_content.substr(0, left_pos) + 
                                    remaining_content.substr(right_pos + symbol_pair.right.length());
                        found_symbol = true;
                        break;
                    }
                }
            }
            
            remaining_content = new_content;
        }
        
        // 添加最终剩余的内容
        if (!remaining_content.empty()) {
            extracted_parts.push_back(remaining_content);
        }
        
        return extracted_parts;
    }
    
    // 按所有分隔符分割字符串
    inline std::vector<std::string> splitByAllSeparators(const std::string& str) const {
        std::vector<std::string> parts;
        
        if (str.empty()) return parts;
        
        size_t start = 0;
        for (size_t i = 0; i <= str.length(); ++i) {
            bool is_separator = false;
            
            if (i == str.length()) {
                is_separator = true;
            } else {
                char c = str[i];
                is_separator = isCommonSeparator(c) || 
                              c == '(' || c == ')' || c == '[' || c == ']' || 
                              c == '{' || c == '}' || c == '"' || c == '\'' ||
                              (i + 1 < str.length() && str[i] == 0xE3 && str[i+1] == 0x80 && 
                               (str[i+2] == 0x8A || str[i+2] == 0x8B || str[i+2] == 0x88 || 
                                str[i+2] == 0x89 || str[i+2] == 0x90 || str[i+2] == 0x91));
            }
            
            if (is_separator) {
                if (i > start) {
                    std::string segment = str.substr(start, i - start);
                    // 去除首尾空格
                    size_t trim_start = 0, trim_end = segment.length();
                    while (trim_start < trim_end && (segment[trim_start] == ' ' || segment[trim_start] == '\t')) {
                        trim_start++;
                    }
                    while (trim_end > trim_start && (segment[trim_end-1] == ' ' || segment[trim_end-1] == '\t')) {
                        trim_end--;
                    }
                    
                    if (trim_start < trim_end) {
                        std::string trimmed = segment.substr(trim_start, trim_end - trim_start);
                        if (!trimmed.empty()) {
                            parts.push_back(trimmed);
                        }
                    }
                }
                start = i + 1;
                // 跳过UTF-8多字节字符
                if (i + 2 < str.length() && (str[i] & 0xF0) == 0xE0) {
                    start = i + 3;
                }
            }
        }
        
        return parts;
    }
    
    // 快速智能分割（处理所有符号）
    inline std::vector<std::string> smartSplitFast(const std::string& music_name) const {
        std::vector<std::string> candidates;
        candidates.reserve(10);
        
        // 1. 原始名称
        candidates.push_back(music_name);
        
        // 2. 处理所有符号（括号、书名号、引号等）
        auto symbol_parts = processAllSymbols(music_name);
        candidates.insert(candidates.end(), symbol_parts.begin(), symbol_parts.end());
        
        // 3. 按分隔符进一步分割每个部分
        std::vector<std::string> final_parts;
        final_parts.reserve(candidates.size() * 2);
        
        for (const auto& part : candidates) {
            if (part.empty()) continue;
            
            // 按所有分隔符分割
            auto sub_parts = splitByAllSeparators(part);
            final_parts.insert(final_parts.end(), sub_parts.begin(), sub_parts.end());
        }
        
        // 4. 合并所有候选结果并去重
        candidates.insert(candidates.end(), final_parts.begin(), final_parts.end());
        
        // 去重（保持顺序）
        std::vector<std::string> unique_candidates;
        unique_candidates.reserve(candidates.size());
        
        std::unordered_set<std::string> seen;
        seen.reserve(candidates.size());
        
        for (const auto& candidate : candidates) {
            if (!candidate.empty() && seen.find(candidate) == seen.end()) {
                seen.insert(candidate);
                unique_candidates.push_back(candidate);
            }
        }
        
        return unique_candidates;
    }
    
    // 优化的最长公共子序列计算
    inline int lcsFast(const std::vector<std::string>& chars1, 
                      const std::vector<std::string>& chars2) const {
        const int m = chars1.size();
        const int n = chars2.size();
        
        if (m == 0 || n == 0) return 0;
        
        // 使用滚动数组优化空间复杂度
        std::vector<int> prev(n + 1, 0);
        std::vector<int> curr(n + 1, 0);
        
        for (int i = 1; i <= m; i++) {
            for (int j = 1; j <= n; j++) {
                if (chars1[i-1] == chars2[j-1]) {
                    curr[j] = prev[j-1] + 1;
                } else {
                    curr[j] = std::max(prev[j], curr[j-1]);
                }
            }
            prev.swap(curr);
            std::fill(curr.begin(), curr.end(), 0);
        }
        
        return prev[n];
    }
    
    // 优化的最长公共子串计算
    inline int longestCommonSubstringFast(const std::vector<std::string>& chars1, 
                                        const std::vector<std::string>& chars2) const {
        const int m = chars1.size();
        const int n = chars2.size();
        
        if (m == 0 || n == 0) return 0;
        
        std::vector<int> prev(n + 1, 0);
        std::vector<int> curr(n + 1, 0);
        int max_len = 0;
        
        for (int i = 1; i <= m; i++) {
            for (int j = 1; j <= n; j++) {
                if (chars1[i-1] == chars2[j-1]) {
                    curr[j] = prev[j-1] + 1;
                    max_len = std::max(max_len, curr[j]);
                } else {
                    curr[j] = 0;
                }
            }
            prev.swap(curr);
            std::fill(curr.begin(), curr.end(), 0);
        }
        
        return max_len;
    }
    
    // 快速字符重叠度计算
    inline double overlapRatioFast(const std::vector<std::string>& target, 
                                 const std::vector<std::string>& candidate) const {
        if (target.empty() || candidate.empty()) return 0.0;
        
        const auto& smaller = (target.size() <= candidate.size()) ? target : candidate;
        const auto& larger = (target.size() <= candidate.size()) ? candidate : target;
        
        std::unordered_set<std::string> small_set(smaller.begin(), smaller.end());
        int common_chars = 0;
        
        for (const auto& ch : larger) {
            if (small_set.find(ch) != small_set.end()) {
                common_chars++;
                small_set.erase(ch);
            }
        }
        
        int total_unique_chars = target.size() + candidate.size() - common_chars;
        return total_unique_chars > 0 ? (double)(common_chars * 2) / total_unique_chars : 0.0;
    }
    
    // 快速相似度计算
    inline double calculateSimilarityFast(const std::string& target_str, 
                                        const std::string& candidate_str) const {
        if (target_str.empty() && candidate_str.empty()) return 1.0;
        if (target_str.empty() || candidate_str.empty()) return 0.0;
        
        // 快速完全匹配检查
        if (target_str == candidate_str) return 1.0;
        
        const auto& target_chars = getCharsFast(target_str);
        const auto& candidate_chars = getCharsFast(candidate_str);
        
        if (target_chars.empty() && candidate_chars.empty()) return 1.0;
        if (target_chars.empty() || candidate_chars.empty()) return 0.0;
        
        const int target_size = target_chars.size();
        const int candidate_size = candidate_chars.size();
        const int max_size = std::max(target_size, candidate_size);
        
        // 快速计算各种相似度指标
        const int lcs_length = lcsFast(target_chars, candidate_chars);
        const double lcs_similarity = (double)lcs_length / max_size;
        
        const double overlap_ratio = overlapRatioFast(target_chars, candidate_chars);
        
        const int common_substring_len = longestCommonSubstringFast(target_chars, candidate_chars);
        const double substring_similarity = (double)common_substring_len / max_size;
        
        // 快速包含关系检查（不区分大小写）
        std::string lower_target = target_str;
        std::string lower_candidate = candidate_str;
        std::transform(lower_target.begin(), lower_target.end(), lower_target.begin(), ::tolower);
        std::transform(lower_candidate.begin(), lower_candidate.end(), lower_candidate.begin(), ::tolower);
        
        const bool contains_bonus = (lower_target.find(lower_candidate) != std::string::npos) ||
                                   (lower_candidate.find(lower_target) != std::string::npos);
        const double contains_weight = contains_bonus ? 0.3 : 0.0;
        
        // 快速连续字符匹配检查
        double continuous_weight = 0.0;
        if (common_substring_len >= 3) {
            continuous_weight = 0.4;
        } else if (common_substring_len >= 2) {
            continuous_weight = 0.2;
        }
        
        // 综合相似度
        const double final_similarity = lcs_similarity * 0.3 + overlap_ratio * 0.2 + 
                                      substring_similarity * 0.3 + contains_weight * 0.1 + 
                                      continuous_weight * 0.1;
        
        return std::min(final_similarity, 1.0);
    }
    
    // 快速字符串预处理
    inline std::string preprocessFast(const std::string& str) const {
        if (str.empty()) return "";
        
        // 快速去除首尾空格和常见无用字符
        size_t start = 0;
        size_t len = str.length();
        
        while (start < len && (str[start] == ' ' || str[start] == '\t' || str[start] == '\r' || str[start] == '\n')) {
            start++;
        }
        
        if (start >= len) return "";
        
        size_t end = len - 1;
        while (end > start && (str[end] == ' ' || str[end] == '\t' || str[end] == '\r' || str[end] == '\n')) {
            end--;
        }
        
        return str.substr(start, end - start + 1);
    }

public:
    /**
     * 全面符号处理的音乐匹配函数
     * @param music_list 音乐列表
     * @param music_name 要匹配的歌曲名称
     * @return 最匹配的歌曲名称
     */
    std::string getBestMatchMusic(const std::vector<std::string>& music_list, 
                                 const std::string& music_name) const {
        if (music_list.empty() || music_name.empty()) {
            return "";
        }
        
        const std::string target = preprocessFast(music_name);
        if (target.empty()) return "";
        
        std::string best_match = "";
        double best_similarity = 0.0;
        const double MIN_SIMILARITY_THRESHOLD = 0.2;
        
        // 预分配临时变量
        std::vector<std::string> candidate_parts;
        candidate_parts.reserve(10);
        
        for (const auto& music : music_list) {
            const std::string candidate = preprocessFast(music);
            if (candidate.empty()) continue;
            
            // 快速完全匹配检查
            if (target == candidate) {
                return music;
            }
            
            // 获取候选名称的所有可能片段
            candidate_parts = smartSplitFast(candidate);
            
            // 计算与每个片段的相似度，取最高值
            double max_part_similarity = 0.0;
            for (const auto& part : candidate_parts) {
                if (part.empty()) continue;
                
                const double similarity = calculateSimilarityFast(target, part);
                if (similarity > max_part_similarity) {
                    max_part_similarity = similarity;
                    if (similarity >= 0.9) break; // 提前退出优化
                }
            }
            
            // 更新最佳匹配
            if (max_part_similarity > best_similarity && max_part_similarity >= MIN_SIMILARITY_THRESHOLD) {
                best_similarity = max_part_similarity;
                best_match = music;
                
                // 如果匹配度很高，提前退出
                if (best_similarity >= 0.8) {
                    break;
                }
            }
        }
        
        return best_similarity >= 0.25 ? best_match : "";
    }
};

// 全局单例实例
const ComprehensiveMusicMatcher& getMusicMatcher() {
    static ComprehensiveMusicMatcher matcher;
    return matcher;
}

// 便捷函数
std::string getBestMatchMusic(const std::vector<std::string>& music_list, 
                             const std::string& music_name) {
    return getMusicMatcher().getBestMatchMusic(music_list, music_name);
}