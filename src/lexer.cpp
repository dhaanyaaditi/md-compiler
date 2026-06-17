// src/lexer.cpp
#include "lexer.h"
#include <regex>
#include <algorithm>
#include <sstream>

Lexer::Lexer(const std::string& source) : source_(source) {}

bool Lexer::is_thematic_break(const std::string& s) {
    std::string t;
    for (char c : s) if (c != ' ') t += c;
    if (t.size() < 3) return false;
    char first = t[0];
    if (first != '-' && first != '*' && first != '_') return false;
    for (char c : t) if (c != first) return false;
    return true;
}

bool Lexer::is_setext_underline(const std::string& s, char& which) {
    std::string t;
    for (char c : s) if (c != ' ') t += c;
    if (t.empty()) return false;
    if (t.find_first_not_of('=') == std::string::npos) { which = '='; return true; }
    if (t.find_first_not_of('-') == std::string::npos) { which = '-'; return true; }
    return false;
}

static int count_leading_spaces(const std::string& s) {
    int n = 0;
    for (char c : s) {
        if (c == ' ') n++;
        else if (c == '\t') n += 4;
        else break;
    }
    return n;
}

Line Lexer::classify(const std::string& raw) const {
    Line line;
    line.raw = raw;
    line.indent = count_leading_spaces(raw);

    std::string trimmed = raw;
    size_t start = trimmed.find_first_not_of(" \t");
    if (start == std::string::npos) {
        line.type = LineType::Blank;
        line.content = "";
        return line;
    }
    trimmed = trimmed.substr(start);
    line.content = trimmed;

    // Heading: # to ######
    {
        size_t i = 0;
        while (i < trimmed.size() && trimmed[i] == '#') i++;
        if (i >= 1 && i <= 6 && (i == trimmed.size() || trimmed[i] == ' ')) {
            line.type = LineType::Heading;
            line.heading_level = static_cast<int>(i);
            line.content = (i < trimmed.size()) ? trimmed.substr(i + 1) : "";
            return line;
        }
    }

    // Fenced code block: ``` or ~~~
    if (trimmed.size() >= 3 &&
        (trimmed[0] == '`' || trimmed[0] == '~')) {
        char fc = trimmed[0];
        size_t i = 0;
        while (i < trimmed.size() && trimmed[i] == fc) i++;
        if (i >= 3) {
            line.type = LineType::FenceOpen;
            line.fence_char = fc;
            line.fence_len = static_cast<int>(i);
            line.fence_lang = trimmed.substr(i);
            // trim whitespace from lang
            size_t l0 = line.fence_lang.find_first_not_of(" \t");
            size_t l1 = line.fence_lang.find_last_not_of(" \t");
            line.fence_lang = (l0 == std::string::npos)
                ? "" : line.fence_lang.substr(l0, l1 - l0 + 1);
            return line;
        }
    }

    // Blockquote
    if (trimmed[0] == '>') {
        line.type = LineType::Blockquote;
        std::string rest = trimmed.substr(1);
        if (!rest.empty() && rest[0] == ' ') rest = rest.substr(1);
        line.content = rest;
        return line;
    }

    // Thematic break (must check before list items, since "---" could be ambiguous)
    if (is_thematic_break(trimmed) && trimmed[0] != '+' ) {
        // distinguish "- - -" thematic break from list marker; if only one dash + text it's a list
        bool all_dashes_or_stars = true;
        for (char c : trimmed) if (c != ' ' && c != '-' && c != '*' && c != '_') all_dashes_or_stars = false;
        if (all_dashes_or_stars) {
            line.type = LineType::ThematicBreak;
            return line;
        }
    }

    // Unordered list item: - * +
    if ((trimmed[0] == '-' || trimmed[0] == '*' || trimmed[0] == '+') &&
        trimmed.size() > 1 && trimmed[1] == ' ') {
        line.type = LineType::UnorderedItem;
        std::string rest = trimmed.substr(2);
        // task list checkbox
        if (rest.size() >= 3 && rest[0] == '[' && rest[2] == ']' &&
            (rest[1] == ' ' || rest[1] == 'x' || rest[1] == 'X')) {
            line.is_task = true;
            line.task_checked = (rest[1] == 'x' || rest[1] == 'X');
            rest = rest.substr(3);
            if (!rest.empty() && rest[0] == ' ') rest = rest.substr(1);
        }
        line.content = rest;
        return line;
    }

    // Ordered list item: 1. 2. etc
    {
        size_t i = 0;
        while (i < trimmed.size() && isdigit(static_cast<unsigned char>(trimmed[i]))) i++;
        if (i > 0 && i < trimmed.size() && (trimmed[i] == '.' || trimmed[i] == ')') &&
            i + 1 < trimmed.size() && trimmed[i + 1] == ' ') {
            line.type = LineType::OrderedItem;
            line.order_num = std::stoll(trimmed.substr(0, i));
            line.content = trimmed.substr(i + 2);
            return line;
        }
    }

    // Table row / separator
    if (trimmed.find('|') != std::string::npos) {
        std::string t2;
        for (char c : trimmed) if (c != ' ') t2 += c;
        bool sep_only = !t2.empty();
        for (char c : t2) if (c != '|' && c != '-' && c != ':') sep_only = false;
        if (sep_only && t2.find('-') != std::string::npos) {
            line.type = LineType::TableSep;
            return line;
        }
        line.type = LineType::TableRow;
        return line;
    }

    // Footnote definition: [^id]:
    if (trimmed.size() > 4 && trimmed[0] == '[' && trimmed[1] == '^') {
        size_t close = trimmed.find("]:");
        if (close != std::string::npos) {
            line.type = LineType::FootnoteDef;
            return line;
        }
    }

    // Setext underline (=== or ---) — checked late since it overlaps thematic break syntax
    char which;
    if (is_setext_underline(trimmed, which)) {
        line.type = (which == '=') ? LineType::SetextH1 : LineType::SetextH2;
        return line;
    }

    // Raw HTML block (starts with <tag>)
    if (trimmed[0] == '<' && trimmed.size() > 1 &&
        (isalpha(static_cast<unsigned char>(trimmed[1])) || trimmed[1] == '/' || trimmed[1] == '!')) {
        line.type = LineType::Html;
        return line;
    }

    line.type = LineType::Text;
    return line;
}

std::vector<Line> Lexer::tokenize() {
    std::vector<Line> lines;
    std::istringstream stream(source_);
    std::string raw;
    while (std::getline(stream, raw)) {
        // strip trailing \r for Windows line endings
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        lines.push_back(classify(raw));
    }
    return lines;
}
