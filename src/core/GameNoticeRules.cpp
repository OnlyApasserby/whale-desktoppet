#include "core/GameNoticeRules.h"

namespace whalepet::core {

namespace {

bool isAsciiSpace(unsigned char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

std::size_t codePointCount(const std::string &text)
{
    std::size_t count = 0;
    for (const unsigned char c : text) {
        if ((c & 0xC0U) != 0x80U) {
            ++count; // 非续字节即一个码点的起点
        }
    }
    return count;
}

// 截断到前 maxChars 个码点（不切断 UTF-8 序列）。
std::string truncateCodePoints(const std::string &text, std::size_t maxChars)
{
    std::size_t count = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if ((c & 0xC0U) != 0x80U) {
            if (count == maxChars) {
                return text.substr(0, i);
            }
            ++count;
        }
    }
    return text;
}

std::string trimSpaces(const std::string &text)
{
    std::size_t begin = 0;
    while (begin < text.size() && isAsciiSpace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin && isAsciiSpace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(begin, end - begin);
}

} // namespace

const char *gameNoticePose(const std::string &tone)
{
    // 白名单之外的 tone 一律 normal：外部源不能指定任意立绘。
    if (tone == "tease") {
        return "meme-smug";
    }
    if (tone == "mock") {
        return "meme-sike";
    }
    if (tone == "danger") {
        return "meme-shock";
    }
    if (tone == "broke") {
        return "meme-broke";
    }
    if (tone == "console") {
        return "meme-smile-pain";
    }
    if (tone == "cry") {
        return "meme-cry";
    }
    if (tone == "celebrate") {
        return "work-celebrate";
    }
    return "game-happy"; // normal / 未知
}

std::string sanitizeGameNoticeText(const std::string &raw)
{
    std::string out;
    out.reserve(raw.size());
    bool lastWasSpace = true; // 同时起到「去首部空白」的作用
    for (const unsigned char c : raw) {
        if (c < 0x20U || c == 0x7FU) {
            if (!lastWasSpace) {
                out.push_back(' ');
                lastWasSpace = true;
            }
            continue;
        }
        if (c == ' ') {
            if (!lastWasSpace) {
                out.push_back(' ');
                lastWasSpace = true;
            }
            continue;
        }
        out.push_back(static_cast<char>(c));
        lastWasSpace = false;
    }
    out = trimSpaces(out);

    if (codePointCount(out) > kGameNoticeMaxTextChars) {
        // 保留 119 个码点 + 一个省略号，总长不超过 120。
        out = trimSpaces(truncateCodePoints(out, kGameNoticeMaxTextChars - 1));
        out += "…";
    }
    return out;
}

std::int64_t clampGameNoticeTtl(std::int64_t ttlMs)
{
    if (ttlMs <= 0) {
        return kGameNoticeDefaultTtlMs;
    }
    if (ttlMs < kGameNoticeMinTtlMs) {
        return kGameNoticeMinTtlMs;
    }
    if (ttlMs > kGameNoticeMaxTtlMs) {
        return kGameNoticeMaxTtlMs;
    }
    return ttlMs;
}

bool gameNoticeExpired(const GameNotice &notice, std::int64_t nowMs)
{
    if (notice.atMs <= 0) {
        return false; // 无时间戳：按未过期处理（向后兼容）
    }
    return notice.atMs + clampGameNoticeTtl(notice.ttlMs) < nowMs;
}

} // namespace whalepet::core
